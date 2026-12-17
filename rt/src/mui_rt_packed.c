/* Loads a packed document: the format is in `docs/COMPRESSED_DOCUMENTS.md`. The
 * decoder reads the packed bytes in small pieces and feeds the XML parser as it
 * goes, so the document never sits in RAM whole. */
#include <string.h>

#include "mui/mui_rt.h"

#if MUI_RT_PACKED

#define CHUNK 32
#define HEADER 9

typedef struct {
    const mui_asset_t *asset;
    uint32_t size, pos;                 /* the packed size, and the next offset to read */
    uint8_t in[CHUNK];
    uint8_t in_n, in_i;
    mui_rt_load_t *load;
    uint8_t *win;
    uint32_t wmask, wsize;
    uint32_t total, out;                /* the size that the header promised, and the bytes made so far */
    uint16_t crc;
    uint8_t buf[CHUNK];
    uint8_t nb;
    bool bad;                           /* the packed data is damaged */
    bool stop;                          /* the XML parser reported an error */
} dec_t;

static uint16_t crc16(uint16_t crc, const uint8_t *p, size_t n)
{
    while (n--) {
        crc ^= (uint16_t)((uint16_t)*p++ << 8);
        for (int i = 0; i < 8; i++) crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
    }
    return crc;
}

static bool at_end(const dec_t *d) { return d->in_i == d->in_n && d->pos >= d->size; }

static int next(dec_t *d)
{
    if (d->in_i == d->in_n) {
        uint32_t left = d->size - d->pos, n = left < CHUNK ? left : CHUNK;
        if (!n) return -1;
        mui_asset_read(d->asset, d->pos, d->in, n);
        d->pos += n;
        d->in_n = (uint8_t)n;
        d->in_i = 0;
    }
    return d->in[d->in_i++];
}

static void flush(dec_t *d)
{
    if (!d->nb) return;
    d->crc = crc16(d->crc, d->buf, d->nb);
    if (!mui_rt_feed(d->load, (const char *)d->buf, d->nb)) d->stop = true;
    d->nb = 0;
}

static void put(dec_t *d, uint8_t c)
{
    if (d->out >= d->total) { d->bad = true; return; }
    if (d->win) d->win[d->out & d->wmask] = c;       /* a stored document has no window */
    d->out++;
    d->buf[d->nb++] = c;
    if (d->nb == CHUNK) flush(d);
}

static void fail(mui_rt_error_t *error, mui_rt_status_t status)
{
    if (!error) return;
    memset(error, 0, sizeof *error);
    error->status = status;
}

mui_rt_doc_t *mui_rt_load_packed(mui_obj_t *parent, const mui_asset_t *asset, uint32_t size, mui_rt_error_t *error)
{
    uint8_t h[HEADER];
    dec_t *d;
    unsigned method, wlog;
    mui_rt_load_t *L;

    if (!asset || size < 2) { fail(error, MUI_RT_E_READ); return NULL; }
    mui_asset_read(asset, 0, h, 2);
    if (h[0] != 'M' || h[1] != 'Z') return mui_rt_load_asset(parent, asset, size, error);  /* plain XML */

    if (size < HEADER) { fail(error, MUI_RT_E_READ); return NULL; }
    mui_asset_read(asset, 0, h, HEADER);
    method = h[2] & 15u;
    wlog = h[3];
    if ((h[2] >> 4) != 1 || method > 1 || wlog < 8 || wlog > 12 || wlog > MUI_RT_PACKED_WINDOW) {
        fail(error, MUI_RT_E_READ);
        return NULL;
    }
    d = (dec_t *)mui_malloc(sizeof *d);
    if (!d) { fail(error, MUI_RT_E_MEMORY); return NULL; }
    memset(d, 0, sizeof *d);
    d->total = (uint32_t)h[4] | ((uint32_t)h[5] << 8) | ((uint32_t)h[6] << 16);
    if (d->total > MUI_RT_PACKED_MAX) { mui_free(d); fail(error, MUI_RT_E_READ); return NULL; }
    d->wsize = 1u << wlog;
    d->wmask = d->wsize - 1;
    if (method == 1) {
        d->win = (uint8_t *)mui_malloc(d->wsize);
        if (!d->win) { mui_free(d); fail(error, MUI_RT_E_MEMORY); return NULL; }
    }
    L = mui_rt_begin(parent);
    if (!L) { mui_free(d->win); mui_free(d); fail(error, MUI_RT_E_MEMORY); return NULL; }
    d->asset = asset;
    d->size = size;
    d->pos = HEADER;
    d->load = L;
    d->crc = 0xFFFF;

    if (method == 0) {
        int c;
        while (!d->stop && !d->bad && (c = next(d)) >= 0) put(d, (uint8_t)c);
    } else {
        while (!d->stop && !d->bad && !at_end(d)) {
            unsigned flags = (unsigned)next(d);
            for (int i = 0; i < 8 && !at_end(d) && !d->stop && !d->bad; i++, flags >>= 1) {
                if (flags & 1) {
                    put(d, (uint8_t)next(d));
                } else {
                    int a = next(d), b;
                    uint32_t dist, len;
                    if (a < 0 || at_end(d)) { d->bad = true; break; }      /* a match needs two bytes */
                    b = next(d);
                    dist = ((uint32_t)a | (((uint32_t)b >> 4) << 8)) + 1;
                    len = ((uint32_t)b & 15u) + 3;
                    if (dist > d->out || dist > d->wsize) { d->bad = true; break; }
                    while (len-- && !d->bad) put(d, d->win[(d->out - dist) & d->wmask]);
                }
            }
        }
    }
    flush(d);
    {
        bool ok = !d->bad && d->out == d->total;
        bool stopped = d->stop;
        bool crc_ok = d->crc == ((uint16_t)h[7] | (uint16_t)((uint16_t)h[8] << 8));
        mui_free(d->win);
        mui_free(d);
        if (stopped) return mui_rt_end(L, error);       /* the parser reports the XML error */
        if (!ok || !crc_ok) {
            mui_rt_abort(L);
            fail(error, MUI_RT_E_READ);
            return NULL;
        }
        return mui_rt_end(L, error);
    }
}

#else
typedef int mui_rt_packed_unused_t;
#endif
