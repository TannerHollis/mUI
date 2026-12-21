/* SPDX-License-Identifier: Apache-2.0 */
/* Asset access: memory-mapped, or streamed from storage by interrupt/DMA.
 * Images and fonts are drawn from here. */
#include "mui_internal.h"

/* One structure, because each separate variable costs its own 4-byte address in every function
 * that uses it. The same goes for the state structures in the other files. */
static struct storage_state {
    volatile bool reading, failed;      /* set by the driver's interrupt */
    bool owns_buf;                      /* `buf` came from the allocator */
    uint8_t *buf;                       /* two halves: one is drawn while the other is read */
    uint32_t half;                      /* the size of a half, in bytes */
    uint32_t start, len;                /* when the current read started, and its size */
    void *dst;                          /* where the current read goes */
    mui_storage_t drv;
} g_store;

bool mui_storage_init(const mui_storage_t *drv, void *buf, uint32_t buf_size)
{
    mui_storage_deinit();
    if (buf && !(buf = mui_align(buf, &buf_size))) return false;
    if (!drv || !drv->read_async || buf_size < 64) return false;
    if (drv->timeout_ms && !mui_has_clock()) return false;
    g_store.owns_buf = !buf;
    g_store.buf = buf ? (uint8_t *)buf : (uint8_t *)mui_malloc_as(MUI_MEM_STORAGE, buf_size & ~7u);
    if (!g_store.buf) return false;
    g_store.half = (buf_size & ~7u) / 2;
    g_store.drv = *drv;
    return true;
}

void mui_storage_deinit(void)
{
    mui_storage_wait();
    if (g_store.owns_buf) mui_free_as(MUI_MEM_STORAGE, g_store.buf);
    g_store.buf = NULL;
    g_store.half = 0;
    memset(&g_store.drv, 0, sizeof g_store.drv);
}

void mui_storage_read_done(void) { g_store.reading = false; }

void mui_storage_read_failed(void)
{
    g_store.failed = true;            /* set first, so the waiter sees it */
    g_store.reading = false;
}

/* Waits for the current read. A failed or timed out read leaves zeros in the
 * destination and goes to the error handler, so drawing carries on. */
void mui_storage_wait(void)
{
    bool timed_out = false;
    while (g_store.reading) {
        if (mui_timed_out(g_store.start, g_store.drv.timeout_ms)) {
            if (g_store.drv.abort) g_store.drv.abort(g_store.drv.ctx);
            g_store.reading = false;
            timed_out = true;
            break;
        }
        if (g_store.drv.idle) g_store.drv.idle(g_store.drv.ctx);
    }
    if (timed_out || g_store.failed) {
        g_store.failed = false;
        if (g_store.dst) memset(g_store.dst, 0, g_store.len);
        mui_report(timed_out ? MUI_ERR_STORAGE_TIMEOUT : MUI_ERR_STORAGE_FAILED);
    }
}

static void start_read(uint32_t addr, void *dst, uint32_t len)
{
    mui_storage_wait();
    if (mui_display_shared_bus()) mui_display_wait();
    g_store.dst = dst;
    g_store.len = len;
    g_store.start = mui_now();
    g_store.reading = true;
    g_store.drv.read_async(g_store.drv.ctx, addr, dst, len);
}

void mui_asset_read(const mui_asset_t *a, uint32_t offset, void *dst, uint32_t len)
{
    if (a->mem) {
        memcpy(dst, a->mem + offset, len);
    } else if (g_store.drv.read_async) {
        start_read(a->addr + offset, dst, len);
        mui_storage_wait();
    } else {
        memset(dst, 0, len);
    }
}

uint32_t mui_stream_capacity(void) { return g_store.half; }

static int chunk_rows(const mui_stream_t *s, int rows)
{
    int n = 1;
    /* several rows fit in one transfer only when they are contiguous */
    if (s->row_len == s->stride) n = (int)(g_store.half / s->row_len);
    return n < rows ? n : rows;
}

static void read_ahead(mui_stream_t *s)
{
    int n = chunk_rows(s, s->rows_left);
    s->pending_rows = n;
    if (n <= 0) return;
    start_read(s->asset->addr + s->offset, g_store.buf + (uint32_t)s->half * g_store.half, s->row_len * (uint32_t)n);
    s->offset += s->stride * (uint32_t)n;
}

void mui_stream_begin(mui_stream_t *s, const mui_asset_t *a, uint32_t offset, uint32_t stride,
                      uint32_t row_len, int rows)
{
    s->asset = a;
    s->offset = offset;
    s->stride = stride;
    s->row_len = row_len;
    s->rows_left = rows;
    s->pending_rows = 0;
    s->half = 0;
    if (!a->mem) {
        if (!g_store.buf || !row_len || row_len > g_store.half) s->rows_left = 0;
        else read_ahead(s);
    }
}

const uint8_t *mui_stream_next(mui_stream_t *s, int *rows, uint32_t *pitch)
{
    if (s->rows_left <= 0) return NULL;
    if (s->asset->mem) {
        *rows = s->rows_left;
        *pitch = s->stride;
        s->rows_left = 0;
        return s->asset->mem + s->offset;
    }
    mui_storage_wait();
    const uint8_t *chunk = g_store.buf + (uint32_t)s->half * g_store.half;
    *rows = s->pending_rows;
    *pitch = s->row_len;
    s->rows_left -= s->pending_rows;
    /* the other half may still be the source of an accelerator transfer */
    mui_2d_sync();
    s->half ^= 1;
    read_ahead(s);
    return chunk;
}

/* ------------------------------------------------------------ verification */

/* CRC-32 (the zlib polynomial), computed bit by bit to save flash. Pass 0 to
 * start, and the previous result to continue. */
uint32_t mui_crc32(uint32_t crc, const uint8_t *p, uint32_t n)
{
    crc = ~crc;
    while (n--) {
        crc ^= *p++;
        for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

/* The CRC of `rows` rows of `len` bytes, which stream with read-ahead */
static uint32_t crc_rows(uint32_t crc, const mui_asset_t *a, uint32_t pos, uint32_t len, uint32_t rows)
{
    mui_stream_t s;
    int n;
    uint32_t pitch;
    const uint8_t *data;
    mui_stream_begin(&s, a, pos, len, len, (int)rows);
    while ((data = mui_stream_next(&s, &n, &pitch)) != NULL)
        for (; n > 0; n--, data += pitch) crc = mui_crc32(crc, data, len);
    return crc;
}

bool mui_asset_verify(const mui_asset_t *a)
{
    uint8_t h[12];
    if (!a || (!a->mem && !g_store.buf)) return false;
    mui_asset_read(a, 0, h, sizeof h);
    if (h[0] != 'M' || (h[1] != 'I' && h[1] != 'F') || h[2] != 1) return false;
    const uint32_t size = mui_rd32(h + 4) - (uint32_t)sizeof h, want = mui_rd32(h + 8);
    if (size > 0xFFFFFFFFu - sizeof h) return false;    /* smaller than its header */
    if (a->mem) return mui_crc32(0, a->mem + sizeof h, size) == want;

    /* whole chunks, and then the tail */
    const uint32_t tail = size % g_store.half, whole = size - tail;
    uint32_t crc = 0;
    if (whole) crc = crc_rows(crc, a, sizeof h, g_store.half, whole / g_store.half);
    if (tail) crc = crc_rows(crc, a, (uint32_t)sizeof h + whole, tail, 1);
    return crc == want;
}
