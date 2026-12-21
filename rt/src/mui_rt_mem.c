/* SPDX-License-Identifier: Apache-2.0 */
/* The memory of each feature, static or from your allocator, as the
 * `MUI_RT_MEM_*` macros choose. The library asks for memory with a kind
 * (`MUI_MEM_SCREEN`, `_IMAGE`, `_DISPLAY`, or `_STORAGE`), and the two functions
 * that `mui_rt_mem_setup()` gives it send each kind where its feature takes
 * memory. A static feature other than the screen never reaches them: its block
 * is given in `mui_display_t` or to `mui_storage_init()`.
 *
 * A static screen is a block with a free list: blocks in address order, each
 * with a header word that holds its size and, in bit 0, whether it is in use.
 * An allocation takes the first free block that fits, and joins the free blocks
 * after it on the way, so freed memory merges again. A screen from your
 * allocator has a header word in each block too, which holds the size asked for,
 * so that `mui_rt_mem_peak()` counts in both modes. A screen's failure counts in
 * `mui_rt_mem_failures`, which a load checks. */
#include <string.h>

#include "mui/mui_rt.h"

#if MUI_RT_MEM_ANY_ALLOC && MUI_CFG_STDLIB_ALLOC
#include <stdlib.h>
#endif

#define ALIGN (sizeof(void *) > 4u ? 8u : 4u)      /* a block's header, and the alignment of what it holds */
#define USED ((size_t)1u)
/* A feature's static block. The size tools report these apart, by their names. */
#define BLOCK(name, size) static uint64_t name[((size) + 7u) / 8u]

extern uint16_t mui_rt_mem_failures;                /* in mui_rt.c: a load checks it */
void mui_report(mui_error_t error);                 /* the library's error handler */

static size_t g_used, g_peak;                       /* the screen's bytes */

static size_t *head(uint8_t *p) { return (size_t *)(void *)p; }

static void count(size_t n)
{
    g_used += n;
    if (g_used > g_peak) g_peak = g_used;
}

/* --------------------------------------------------------- your allocator */

#if MUI_RT_MEM_ANY_ALLOC

static struct {
    void *(*alloc)(size_t, void *);
    void (*release)(void *, void *);
    void *ctx;
} g_heap;

void *mui_rt_malloc(size_t n, void *ctx)
{
    (void)ctx;
#if MUI_CFG_STDLIB_ALLOC
    return malloc(n);
#else
    (void)n;
    return NULL;
#endif
}

void mui_rt_free(void *p, void *ctx)
{
    (void)ctx;
#if MUI_CFG_STDLIB_ALLOC
    free(p);
#else
    (void)p;
#endif
}

void mui_rt_set_heap(void *(*alloc)(size_t, void *), void (*release)(void *, void *), void *ctx)
{
    g_heap.alloc = alloc;
    g_heap.release = release;
    g_heap.ctx = ctx;
}

/* Memory from your allocator, for the runtime and the library */
void *mui_rt_mem_take(size_t n)
{
#if MUI_CFG_STDLIB_ALLOC
    if (!g_heap.alloc) return malloc(n);
#endif
    return g_heap.alloc ? g_heap.alloc(n, g_heap.ctx) : NULL;
}

void mui_rt_mem_give(void *p)
{
    if (!p) return;
#if MUI_CFG_STDLIB_ALLOC
    if (!g_heap.alloc) {
        free(p);
        return;
    }
#endif
    if (g_heap.release) g_heap.release(p, g_heap.ctx);
}

#endif

/* ---------------------------------------------------------------- the screen */

#if !MUI_RT_MEM_SCREEN

BLOCK(g_mui_screen, MUI_RT_MEM_SCREEN_SIZE);
#define SCREEN_BYTES (sizeof g_mui_screen & ~(size_t)(ALIGN - 1u))

static void *screen_alloc(size_t n)
{
    const size_t need = ALIGN + ((n + ALIGN - 1u) & ~(size_t)(ALIGN - 1u));
    uint8_t *base = (uint8_t *)g_mui_screen, *end = base + SCREEN_BYTES;
    if (!*head(base)) *head(base) = SCREEN_BYTES;   /* the first use: one free block */
    for (uint8_t *p = base; p < end; p += *head(p) & ~USED) {
        if (*head(p) & USED) continue;
        while (p + *head(p) < end && !(*head(p + *head(p)) & USED)) *head(p) += *head(p + *head(p));
        const size_t have = *head(p);
        if (have < need) continue;
        if (have - need >= 2u * ALIGN) {            /* split: the rest stays free */
            *head(p + need) = have - need;
            *head(p) = need;
        }
        count(*head(p));
        *head(p) |= USED;
        return p + ALIGN;
    }
    return NULL;
}

static void screen_free(void *ptr)
{
    uint8_t *p = (uint8_t *)ptr - ALIGN;
    if (!(*head(p) & USED)) return;
    *head(p) &= ~USED;
    g_used -= *head(p);
}

#else

static void *screen_alloc(size_t n)
{
    uint8_t *p = n <= (size_t)-1 - ALIGN ? (uint8_t *)mui_rt_mem_take(ALIGN + n) : NULL;
    if (!p) return NULL;
    *head(p) = n;
    count(n);
    return p + ALIGN;
}

static void screen_free(void *ptr)
{
    uint8_t *p = (uint8_t *)ptr - ALIGN;
    g_used -= *head(p);
    mui_rt_mem_give(p);
}

#endif

/* ------------------------------------------------- what the library calls */

static void *lib_alloc(size_t n, uint8_t kind, void *ctx)
{
    (void)ctx;
    if (kind == MUI_MEM_SCREEN) {
        void *p = screen_alloc(n);
        if (!p) mui_rt_mem_failures++;
        return p;
    }
#if MUI_RT_MEM_IMAGE || MUI_RT_MEM_DISPLAY || MUI_RT_MEM_STORAGE
    if ((kind == MUI_MEM_IMAGE && MUI_RT_MEM_IMAGE) || (kind == MUI_MEM_DISPLAY && MUI_RT_MEM_DISPLAY) ||
        (kind == MUI_MEM_STORAGE && MUI_RT_MEM_STORAGE))
        return mui_rt_mem_take(n);
#endif
    return NULL;                                    /* a static feature whose block was too small, or not given */
}

static void lib_free(void *p, uint8_t kind, void *ctx)
{
    (void)ctx;
    if (kind == MUI_MEM_SCREEN) screen_free(p);
#if MUI_RT_MEM_IMAGE || MUI_RT_MEM_DISPLAY || MUI_RT_MEM_STORAGE
    else mui_rt_mem_give(p);
#endif
}

#if !MUI_RT_MEM_IMAGE
BLOCK(g_mui_image, MUI_RT_MEM_IMAGE_SIZE);
#endif
#if !MUI_RT_MEM_DISPLAY
BLOCK(g_mui_display, MUI_RT_MEM_DISPLAY_SIZE);
#endif
#if !MUI_RT_MEM_STORAGE
BLOCK(g_mui_storage, MUI_RT_MEM_STORAGE_SIZE);
#endif

bool mui_rt_mem_setup(mui_display_t *display)
{
#if MUI_RT_MEM_ANY_ALLOC && !MUI_CFG_STDLIB_ALLOC
    if (!g_heap.alloc) {
        mui_report(MUI_ERR_NO_HEAP);
        return false;
    }
#endif
    g_used = g_peak = 0;
#if !MUI_RT_MEM_SCREEN
    *head((uint8_t *)g_mui_screen) = 0;             /* the free list starts again at its first use */
#endif
    mui_set_allocator(lib_alloc, lib_free, NULL);
    if (!display) return true;
#if !MUI_RT_MEM_IMAGE
    if (!display->work) {
        display->work = g_mui_image;
        display->work_size = sizeof g_mui_image;
    }
#endif
#if !MUI_RT_MEM_DISPLAY
    if (!display->framebuffer && !display->bands[0]) {
        const size_t band = (size_t)MUI_STRIDE(display->width) * display->band_lines;
        if (band * (display->double_buffer ? 2u : 1u) > sizeof g_mui_display) {
            mui_report(MUI_ERR_NO_MEMORY);
            return false;
        }
        display->bands[0] = (uint8_t *)g_mui_display;
        display->bands[1] = display->double_buffer ? (uint8_t *)g_mui_display + band : NULL;
    }
#endif
    return true;
}

bool mui_rt_storage_init(const mui_storage_t *drv)
{
#if MUI_RT_MEM_STORAGE
    return mui_storage_init(drv, NULL, MUI_RT_MEM_STORAGE_SIZE);
#else
    return mui_storage_init(drv, g_mui_storage, sizeof g_mui_storage);
#endif
}

size_t mui_rt_mem_peak(void) { return g_peak; }
