/* SPDX-License-Identifier: Apache-2.0 */
/* Asset access: memory-mapped, or streamed from storage by interrupt/DMA.
 * Images and fonts are drawn from here. */
#include "mui_internal.h"

static mui_storage_t g_drv;
static uint8_t *g_buf;
static bool g_owns_buf;
static uint32_t g_half;
static volatile bool g_reading, g_failed;
static uint32_t g_start, g_len;
static void *g_dst;

bool mui_storage_init(const mui_storage_t *drv, void *buf, uint32_t buf_size)
{
    mui_storage_deinit();
    if (buf) {                  /* align to 8 */
        uint32_t skip = (uint32_t)((8u - ((uintptr_t)buf & 7u)) & 7u);
        buf_size = buf_size > skip ? buf_size - skip : 0;
        buf = (uint8_t *)buf + skip;
    }
    if (!drv || !drv->read_async || buf_size < 64) return false;
    if (drv->timeout_ms && !mui_has_clock()) return false;
    g_owns_buf = !buf;
    g_buf = buf ? (uint8_t *)buf : (uint8_t *)mui_malloc_as(MUI_MEM_STORAGE, buf_size & ~7u);
    if (!g_buf) return false;
    g_half = (buf_size & ~7u) / 2;
    g_drv = *drv;
    return true;
}

void mui_storage_deinit(void)
{
    mui_storage_wait();
    if (g_owns_buf) mui_free_as(MUI_MEM_STORAGE, g_buf);
    g_buf = NULL;
    g_half = 0;
    memset(&g_drv, 0, sizeof g_drv);
}

void mui_storage_read_done(void) { g_reading = false; }

void mui_storage_read_failed(void)
{
    g_failed = true;            /* set first, so the waiter sees it */
    g_reading = false;
}

/* Waits for the current read. A failed or timed out read leaves zeros in the
 * destination and goes to the error handler, so drawing carries on. */
void mui_storage_wait(void)
{
    bool timed_out = false;
    while (g_reading) {
        if (mui_timed_out(g_start, g_drv.timeout_ms)) {
            if (g_drv.abort) g_drv.abort(g_drv.ctx);
            g_reading = false;
            timed_out = true;
            break;
        }
        if (g_drv.idle) g_drv.idle(g_drv.ctx);
    }
    if (timed_out || g_failed) {
        g_failed = false;
        if (g_dst) memset(g_dst, 0, g_len);
        mui_report(timed_out ? MUI_ERR_STORAGE_TIMEOUT : MUI_ERR_STORAGE_FAILED);
    }
}

static void start_read(uint32_t addr, void *dst, uint32_t len)
{
    mui_storage_wait();
    if (mui_display_shared_bus()) mui_display_wait();
    g_dst = dst;
    g_len = len;
    g_start = mui_now();
    g_reading = true;
    g_drv.read_async(g_drv.ctx, addr, dst, len);
}

void mui_asset_read(const mui_asset_t *a, uint32_t offset, void *dst, uint32_t len)
{
    if (a->mem) {
        memcpy(dst, a->mem + offset, len);
    } else if (g_drv.read_async) {
        start_read(a->addr + offset, dst, len);
        mui_storage_wait();
    } else {
        memset(dst, 0, len);
    }
}

uint32_t mui_stream_capacity(void) { return g_half; }

static int chunk_rows(const mui_stream_t *s, int rows)
{
    int n = 1;
    /* several rows fit in one transfer only when they are contiguous */
    if (s->row_len == s->stride) n = (int)(g_half / s->row_len);
    return n < rows ? n : rows;
}

static void read_ahead(mui_stream_t *s)
{
    int n = chunk_rows(s, s->rows_left);
    s->pending_rows = n;
    if (n <= 0) return;
    start_read(s->asset->addr + s->offset, g_buf + (uint32_t)s->half * g_half, s->row_len * (uint32_t)n);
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
        if (!g_buf || !row_len || row_len > g_half) s->rows_left = 0;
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
    const uint8_t *chunk = g_buf + (uint32_t)s->half * g_half;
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

bool mui_asset_verify(const mui_asset_t *a)
{
    uint8_t h[12];
    if (!a || (!a->mem && !g_buf)) return false;
    mui_asset_read(a, 0, h, sizeof h);
    if (h[0] != 'M' || (h[1] != 'I' && h[1] != 'F') || h[2] != 1) return false;
    uint32_t size = mui_rd32(h + 4), want = mui_rd32(h + 8);
    if (size < sizeof h) return false;
    if (a->mem) return mui_crc32(0, a->mem + sizeof h, size - (uint32_t)sizeof h) == want;

    /* whole chunks stream with read-ahead, and the tail is one more read */
    uint32_t crc = 0, pos = sizeof h, chunk = g_half;
    uint32_t whole = (size - pos) / chunk;
    if (whole) {
        mui_stream_t s;
        int rows;
        uint32_t pitch;
        const uint8_t *data;
        mui_stream_begin(&s, a, pos, chunk, chunk, (int)whole);
        while ((data = mui_stream_next(&s, &rows, &pitch)) != NULL)
            for (int r = 0; r < rows; r++) crc = mui_crc32(crc, data + (uint32_t)r * pitch, chunk);
        pos += whole * chunk;
    }
    if (pos < size) {
        mui_stream_t s;
        int rows;
        uint32_t pitch;
        mui_stream_begin(&s, a, pos, size - pos, size - pos, 1);
        const uint8_t *data = mui_stream_next(&s, &rows, &pitch);
        if (!data) return false;
        crc = mui_crc32(crc, data, size - pos);
    }
    return crc == want;
}
