/* SPDX-License-Identifier: Apache-2.0 */
/* Line-by-line drawing must give the same pixels as the normal renderer. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../src/mui_internal.h"
#include "scan_scene.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <pthread.h>
#include <sched.h>
#endif

#define W 240
#define H 160
#define STRIDE MUI_STRIDE(W)

static int failures;
#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); failures++; } } while (0)

static uint8_t want[STRIDE * H], got[STRIDE * H + 4], work[4096];
static int allocs, errors;
static mui_error_t last_error;

static void *count_alloc(size_t n, uint8_t kind, void *c) { (void)kind; (void)c; allocs++; return malloc(n); }
static void count_free(void *p, uint8_t kind, void *c) { (void)kind; (void)c; allocs++; free(p); }
static void on_error(mui_error_t e, void *u) { (void)u; errors++; last_error = e; }

static void scan_start(uint32_t work_size)
{
    mui_scan_t s = { W, H, work, work_size };
    CHECK(mui_scan_init(&s));
}

static void variant(int n)
{
    if (n == 1) { mui_label_set_text(scene_label, "Another text"); mui_obj_set_pos(scene_label, 30, 60); }
#if MUI_USE_IMG_SCALE
    if (n == 2) {
        for (int i = 0; i < 7; i++) {
            mui_obj_t *o = mui_image_create(mui_screen(), &scene_images[i]);
            mui_image_set_scale(o, 3);
            mui_obj_set_pos(o, (int16_t)(i * 30 - 20), (int16_t)(i * 9 - 11));
        }
    }
#endif
}

static void reference(int n)
{
    mui_display_t d = { 0 };
    d.width = W; d.height = H; d.framebuffer = want;
    memset(want, 0xA5, sizeof want);
    CHECK(mui_init(&d));
    scene_build(W, H);
    if (n) variant(n);
    mui_refresh();
    mui_deinit();
}

/* Draws a frame with slices of one size, from the top, or from the bottom */
static void frame(int slice, bool up, uint8_t *to)
{
    memset(to, 0x5A, STRIDE * H);
    CHECK(mui_scan_begin());
    for (int i = 0; i < H; i += slice) {
        int n = H - i < slice ? H - i : slice, y = up ? H - i - n : i;
        CHECK(mui_scan_lines((int16_t)y, (int16_t)n, to + (uint32_t)y * STRIDE));
    }
    mui_scan_end();
}

static void test_pixels(void)
{
    static const int slices[] = { 1, 2, 3, 7, 16, H };
    for (int n = 0; n < 3; n++) {
        reference(n);
        scan_start(sizeof work);
        scene_build(W, H);
        if (n) variant(n);
        mui_scan_unlock();
        allocs = 0;
        for (size_t i = 0; i < sizeof slices / sizeof slices[0]; i++) {
            frame(slices[i], false, got);
            CHECK(!memcmp(want, got, sizeof want));
            frame(slices[i], true, got);
            CHECK(!memcmp(want, got, sizeof want));
            frame(slices[i], false, got + 1);       /* a buffer that isn't aligned */
            CHECK(!memcmp(want, got + 1, sizeof want));
        }
        CHECK(allocs == 0);                         /* drawing never uses the allocator */
        mui_deinit();
    }
}

/* Late video code drops lines. The lines that it does draw are still right. */
static void test_late(void)
{
    uint8_t line[STRIDE];
    reference(0);
    scan_start(sizeof work);
    scene_build(W, H);
    mui_scan_unlock();
    CHECK(mui_scan_begin());
    for (int y = 0; y < H; y += 1 + (y * 7) % 5) {
        CHECK(mui_scan_lines((int16_t)y, 1, line));
        CHECK(mui_scan_lines((int16_t)y, 1, line));     /* line doubling */
        CHECK(!memcmp(line, want + (uint32_t)y * STRIDE, STRIDE));
    }
    mui_scan_end();
    mui_deinit();
}

static void test_turns(void)
{
    uint8_t line[STRIDE];
    CHECK(!mui_scan_init(NULL));
    CHECK(!mui_scan_begin());                   /* before the start */
    CHECK(!mui_scan_lines(0, 1, line));
    reference(0);
    scan_start(sizeof work);
    CHECK(mui_scan_lock());                     /* the application has them already */
    CHECK(!mui_scan_begin());
    CHECK(!mui_scan_lines(0, 1, line));
    scene_build(W, H);
    CHECK(!mui_refresh_step());                 /* nothing for the normal renderer */
    mui_scan_unlock();
    mui_scan_unlock();

    CHECK(mui_scan_begin());
    CHECK(mui_scan_begin());
    CHECK(!mui_scan_lock());
    CHECK(!mui_scan_lines(-1, 1, line) && !mui_scan_lines(H, 1, line) && !mui_scan_lines(H - 1, 2, line));
    CHECK(!mui_scan_lines(0, 0, line) && !mui_scan_lines(0, 1, NULL));
    CHECK(mui_scan_lines(H - 1, 1, line));
    mui_scan_end();
    CHECK(!mui_scan_lines(0, 1, line));

    /* a change without the lock is reported */
    errors = 0;
    mui_invalidate_all();
    CHECK(errors == 1 && last_error == MUI_ERR_NOT_LOCKED);

    /* a change shows in the next frame, with the layout done */
    CHECK(mui_scan_lock());
    CHECK(!mui_scan_begin());
    variant(1);
    mui_scan_unlock();
    CHECK(errors == 1);
    frame(1, false, got);
    reference(1);
    CHECK(!memcmp(want, got, sizeof want));
    mui_deinit();

    /* without work memory, the images that need it are missing, and it's reported */
    scan_start(0);
    scene_build(W, H);
    mui_scan_unlock();
    errors = 0;
    frame(1, false, got);
    CHECK(errors > 0 && last_error == MUI_ERR_NO_MEMORY);
    mui_deinit();
}

/* ---------------------------------------------------------------- two threads */

#define FRAMES 4000
static volatile bool stop;
static mui_obj_t *box;
static int torn;
static volatile int drawn;

/* The screen has one color. A frame with two colors shows half of a change. */
static void video(void)
{
    uint8_t first[STRIDE], line[STRIDE];
    while (!stop) {
        if (!mui_scan_begin()) continue;
        mui_scan_lines(0, 1, first);
        for (int y = 1; y < 32; y++) {
            mui_scan_lines((int16_t)y, 1, line);
            if (memcmp(first, line, STRIDE)) torn++;
        }
        mui_scan_end();
        drawn++;
#ifdef _WIN32
        SwitchToThread();
#else
        sched_yield();
#endif
    }
}

#ifdef _WIN32
static DWORD WINAPI run(void *p) { (void)p; video(); return 0; }
#else
static void *run(void *p) { (void)p; video(); return NULL; }
#endif

static void test_threads(void)
{
    scan_start(0);
    mui_scan_unlock();
    stop = false;
#ifdef _WIN32
    HANDLE t = CreateThread(NULL, 0, run, NULL, 0, NULL);
#else
    pthread_t t;
    pthread_create(&t, NULL, run, NULL);
#endif
    for (int i = 0; i < FRAMES || drawn < FRAMES;) {
        if (!mui_scan_lock()) continue;
        /* delete and create, so that a mistake reads freed memory */
        mui_obj_delete(box);
        mui_style()->background = i & 1 ? MUI_RGB(255, 255, 255) : 0;
        box = mui_label_create(mui_screen(), "");
        mui_obj_invalidate(mui_screen());
        mui_scan_unlock();
        i++;
    }
    stop = true;
#ifdef _WIN32
    WaitForSingleObject(t, INFINITE);
    CloseHandle(t);
#else
    pthread_join(t, NULL);
#endif
    CHECK(torn == 0);
    CHECK(drawn > 0);
    mui_deinit();
}

int main(void)
{
    mui_set_allocator(count_alloc, count_free, NULL);
    mui_set_error_handler(on_error, NULL);
    test_pixels();
    test_late();
    test_turns();
    test_threads();
    printf(failures ? "%d failures\n" : "ok\n", failures);
    return failures != 0;
}
