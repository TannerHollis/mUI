/* Baked images and bitmap fonts. Formats are written by tools/mg_bake.c */
#include "mg_internal.h"

#define IMG_HEADER 8u       /* 'M' 'I' format native_format w16 h16 */
#define FONT_HEADER 12u     /* 'M' 'F' bpp 0 height16 ascent16 first16 count16 */
#define GLYPH_SIZE 12u      /* offset32 w h xoff yoff advance pad[3] */

/* Blit a w*h source whose rows are stride bytes apart to screen position x,y.
 * Only the visible part is read, one stream chunk at a time. */
static void blit(mg_canvas_t *c, int x, int y, int w, int h, const mg_asset_t *a, uint32_t offset,
                 uint32_t stride, int format, mg_color_t color)
{
    mg_rect_t vis = mg_rect(x, y, w, h);
    if (!mg_rect_intersect(&vis, c->clip)) return;

    int bpp = format == MG_IMG_NATIVE ? MG_BPP : format;
    int piece = vis.w;
    if (!a->mem) {
        int fit = (int)((mg_stream_capacity() * 8u - 7u) / (uint32_t)bpp);
        if (piece > fit) piece = fit;
    }
    if (piece <= 0) return;

    for (int px = vis.x; px < vis.x + vis.w; px += piece) {
        int pw = vis.x + vis.w - px < piece ? vis.x + vis.w - px : piece;
        uint32_t first_bit = (uint32_t)(px - x) * (uint32_t)bpp;
        uint32_t byte0 = first_bit / 8u;
        uint32_t len = (first_bit + (uint32_t)pw * (uint32_t)bpp + 7u) / 8u - byte0;
        int16_t src_x = (int16_t)((first_bit % 8u) / (uint32_t)bpp);

        mg_stream_t s;
        mg_stream_begin(&s, a, offset + (uint32_t)(vis.y - y) * stride + byte0, stride, len, vis.h);
        int dy = vis.y, rows;
        uint32_t pitch;
        const uint8_t *data;
        while ((data = mg_stream_next(&s, &rows, &pitch)) != NULL) {
            mg_rect_t r = mg_rect(px - c->ox, dy - c->oy, pw, rows);
            if (format == MG_IMG_NATIVE) mg_2d_copy(&c->surf, r, data, pitch, src_x);
            else if (format == MG_IMG_ARGB) mg_2d_blend_argb(&c->surf, r, data, pitch, src_x);
            else mg_2d_blend_mask(&c->surf, r, data, pitch, src_x, (uint8_t)format, color);
            dy += rows;
        }
    }
}

/* -------------------------------------------------------------------- image */

static bool image_header(const mg_image_t *img, uint8_t *h)
{
    if (!img) return false;
    mg_asset_read(&img->asset, 0, h, IMG_HEADER);
    if (h[0] != 'M' || h[1] != 'I') return false;
    return h[2] != MG_IMG_NATIVE || h[3] == MG_CFG_FORMAT;
}

bool mg_image_size(const mg_image_t *img, int16_t *w, int16_t *h)
{
    uint8_t hdr[IMG_HEADER];
    if (!image_header(img, hdr)) return false;
    if (w) *w = (int16_t)mg_rd16(hdr + 4);
    if (h) *h = (int16_t)mg_rd16(hdr + 6);
    return true;
}

void mg_draw_image(mg_canvas_t *c, int16_t x, int16_t y, const mg_image_t *img, mg_color_t tint)
{
    uint8_t h[IMG_HEADER];
    if (!image_header(img, h)) return;
    int w = mg_rd16(h + 4), rows = mg_rd16(h + 6);
    int bpp = h[2] == MG_IMG_NATIVE ? MG_BPP : h[2];
    blit(c, x, y, w, rows, &img->asset, IMG_HEADER, ((uint32_t)w * (uint32_t)bpp + 7u) / 8u, h[2], tint);
}

/* --------------------------------------------------------------------- text */

typedef struct {
    uint8_t bpp;
    int16_t height;
    uint16_t first, count;
} font_info_t;

static bool font_info(const mg_font_t *f, font_info_t *i)
{
    uint8_t h[FONT_HEADER];
    if (!f) return false;
    mg_asset_read(&f->asset, 0, h, FONT_HEADER);
    if (h[0] != 'M' || h[1] != 'F') return false;
    i->bpp = h[2];
    i->height = (int16_t)mg_rd16(h + 4);
    i->first = mg_rd16(h + 8);
    i->count = mg_rd16(h + 10);
    return true;
}

static uint32_t utf8_next(const char **s)
{
    const uint8_t *p = (const uint8_t *)*s;
    uint32_t cp = *p++;
    int extra = cp >= 0xF0 ? 3 : cp >= 0xE0 ? 2 : cp >= 0xC0 ? 1 : 0;
    if (extra) cp &= 0x3Fu >> extra;
    while (extra-- && (*p & 0xC0u) == 0x80u) cp = (cp << 6) | (*p++ & 0x3Fu);
    *s = (const char *)p;
    return cp;
}

static bool glyph_read(const mg_font_t *f, const font_info_t *i, uint32_t cp, uint8_t *g)
{
    if (cp < i->first || cp >= (uint32_t)i->first + i->count) cp = '?';
    if (cp < i->first || cp >= (uint32_t)i->first + i->count) return false;
    mg_asset_read(&f->asset, FONT_HEADER + (cp - i->first) * GLYPH_SIZE, g, GLYPH_SIZE);
    return true;
}

int16_t mg_font_height(const mg_font_t *font)
{
    font_info_t i;
    return font_info(font, &i) ? i.height : 0;
}

int16_t mg_text_width(const mg_font_t *font, const char *text)
{
    font_info_t i;
    uint8_t g[GLYPH_SIZE];
    int w = 0;
    if (!text || !font_info(font, &i)) return 0;
    while (*text)
        if (glyph_read(font, &i, utf8_next(&text), g)) w += g[8];
    return (int16_t)w;
}

int16_t mg_draw_text(mg_canvas_t *c, int16_t x, int16_t y, const mg_font_t *font,
                     const char *text, mg_color_t color)
{
    font_info_t i;
    uint8_t g[GLYPH_SIZE];
    int pen = x;
    if (!text || !font_info(font, &i)) return 0;
    /* skip the whole line when it is outside the current band */
    if (y >= c->clip.y + c->clip.h || y + i.height <= c->clip.y) return 0;
    while (*text && pen < c->clip.x + c->clip.w) {
        if (!glyph_read(font, &i, utf8_next(&text), g)) continue;
        int w = g[4], h = g[5];
        if (w && h)
            blit(c, pen + (int8_t)g[6], y + (int8_t)g[7], w, h, &font->asset, mg_rd32(g),
                 ((uint32_t)w * i.bpp + 7u) / 8u, i.bpp, color);
        pen += g[8];
    }
    return (int16_t)(pen - x);
}
