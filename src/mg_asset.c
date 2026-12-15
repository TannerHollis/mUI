/* Asset access: memory-mapped, or streamed from storage by interrupt/DMA.
 * Images and fonts are drawn from here. */
#include "mg_internal.h"

static mg_storage_t g_drv;
static uint8_t *g_buf;
static uint32_t g_half;
static volatile bool g_reading;

bool mg_storage_init(const mg_storage_t *drv, uint32_t buf_size)
{
    mg_storage_deinit();
    if (!drv || !drv->read_async || buf_size < 64) return false;
    g_buf = (uint8_t *)mg_malloc(buf_size & ~7u);
    if (!g_buf) return false;
    g_half = (buf_size & ~7u) / 2;
    g_drv = *drv;
    return true;
}

void mg_storage_deinit(void)
{
    mg_storage_wait();
    mg_free(g_buf);
    g_buf = NULL;
    g_half = 0;
    memset(&g_drv, 0, sizeof g_drv);
}

void mg_storage_read_done(void) { g_reading = false; }

void mg_storage_wait(void)
{
    while (g_reading)
        if (g_drv.idle) g_drv.idle(g_drv.ctx);
}

static void start_read(uint32_t addr, void *dst, uint32_t len)
{
    mg_storage_wait();
    if (mg_display_shared_bus()) mg_display_wait();
    g_reading = true;
    g_drv.read_async(g_drv.ctx, addr, dst, len);
}

void mg_asset_read(const mg_asset_t *a, uint32_t offset, void *dst, uint32_t len)
{
    if (a->mem) {
        memcpy(dst, a->mem + offset, len);
    } else if (g_drv.read_async) {
        start_read(a->addr + offset, dst, len);
        mg_storage_wait();
    } else {
        memset(dst, 0, len);
    }
}

uint32_t mg_stream_capacity(void) { return g_half; }

static int chunk_rows(const mg_stream_t *s, int rows)
{
    int n = 1;
    /* several rows fit in one transfer only when they are contiguous */
    if (s->row_len == s->stride) n = (int)(g_half / s->row_len);
    return n < rows ? n : rows;
}

static void read_ahead(mg_stream_t *s)
{
    int n = chunk_rows(s, s->rows_left);
    s->pending_rows = n;
    if (n <= 0) return;
    start_read(s->asset->addr + s->offset, g_buf + (uint32_t)s->half * g_half, s->row_len * (uint32_t)n);
    s->offset += s->stride * (uint32_t)n;
}

void mg_stream_begin(mg_stream_t *s, const mg_asset_t *a, uint32_t offset, uint32_t stride,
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

const uint8_t *mg_stream_next(mg_stream_t *s, int *rows, uint32_t *pitch)
{
    if (s->rows_left <= 0) return NULL;
    if (s->asset->mem) {
        *rows = s->rows_left;
        *pitch = s->stride;
        s->rows_left = 0;
        return s->asset->mem + s->offset;
    }
    mg_storage_wait();
    const uint8_t *chunk = g_buf + (uint32_t)s->half * g_half;
    *rows = s->pending_rows;
    *pitch = s->row_len;
    s->rows_left -= s->pending_rows;
    /* the other half may still be the source of an accelerator transfer */
    mg_2d_sync();
    s->half ^= 1;
    read_ahead(s);
    return chunk;
}
