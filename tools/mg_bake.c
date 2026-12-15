/* Host tool: turns TTF fonts and PNG images into mgui assets.
 *
 *   mg_bake font  <in.ttf> <pixel_size> <bpp 1|2|4|8> <name> <out.c> [out.bin]
 *   mg_bake image <in.png> <native|a1|a2|a4|a8|argb> <format> <name> <out.c> [out.bin]
 *
 * <format> is the target MG_CFG_FORMAT: mono1 gray4 gray8 rgb565 rgb565swap
 * rgb888 argb8888. It only matters for native images. The .bin file holds the
 * same bytes as the C array, for programming into external flash. */
#define _CRT_SECURE_NO_WARNINGS
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lodepng.h"
#include "schrift.h"

typedef struct { uint8_t *p; size_t n, cap; } buf_t;

static void fail(const char *msg, const char *what)
{
    fprintf(stderr, "mg_bake: %s %s\n", msg, what ? what : "");
    exit(1);
}

static void put(buf_t *b, uint8_t v)
{
    if (b->n == b->cap) {
        b->cap = b->cap ? b->cap * 2 : 1024;
        b->p = (uint8_t *)realloc(b->p, b->cap);
        if (!b->p) fail("out of memory", NULL);
    }
    b->p[b->n++] = v;
}
static void put16(buf_t *b, unsigned v) { put(b, (uint8_t)v); put(b, (uint8_t)(v >> 8)); }
static void put32(buf_t *b, uint32_t v) { put16(b, v & 0xFFFF); put16(b, v >> 16); }

/* pack 8-bit coverage values into rows of bpp-bit pixels, MSB first */
static void put_mask(buf_t *b, const uint8_t *px, int w, int h, int bpp)
{
    for (int y = 0; y < h; y++) {
        unsigned acc = 0;
        int bits = 0;
        for (int x = 0; x < w; x++) {
            unsigned max = (1u << bpp) - 1u;
            acc = (acc << bpp) | ((px[y * w + x] * max + 127u) / 255u);
            bits += bpp;
            if (bits == 8) { put(b, (uint8_t)acc); acc = 0; bits = 0; }
        }
        if (bits) put(b, (uint8_t)(acc << (8 - bits)));
    }
}

static void bake_font(buf_t *b, const char *path, int size, int bpp)
{
    enum { FIRST = 32, COUNT = 95 };
    SFT sft = { 0 };
    SFT_LMetrics line;
    buf_t pixels = { 0 };
    sft.xScale = sft.yScale = size;
    sft.flags = SFT_DOWNWARD_Y;
    sft.font = sft_loadfile(path);
    if (!sft.font || sft_lmetrics(&sft, &line)) fail("cannot load font", path);
    int ascent = (int)(line.ascender + 0.999), height = (int)(line.ascender - line.descender + 0.999);

    put(b, 'M'); put(b, 'F'); put(b, (uint8_t)bpp); put(b, 0);
    put16(b, (unsigned)height); put16(b, (unsigned)ascent); put16(b, FIRST); put16(b, COUNT);

    for (int cp = FIRST; cp < FIRST + COUNT; cp++) {
        SFT_Glyph gid;
        SFT_GMetrics m;
        if (sft_lookup(&sft, (SFT_UChar)cp, &gid) || sft_gmetrics(&sft, gid, &m)) fail("bad glyph", path);
        int w = m.minWidth, h = m.minHeight;
        if (cp == ' ') w = h = 0;
        if (w > 255 || h > 255) fail("font size too large", NULL);
        put32(b, (uint32_t)(12 + COUNT * 12 + pixels.n));
        put(b, (uint8_t)w);
        put(b, (uint8_t)h);
        put(b, (uint8_t)(int8_t)(int)(m.leftSideBearing + (m.leftSideBearing < 0 ? -0.5 : 0.5)));
        put(b, (uint8_t)(int8_t)(ascent + m.yOffset));
        put(b, (uint8_t)(m.advanceWidth + 0.5));
        put(b, 0); put(b, 0); put(b, 0);
        if (w && h) {
            SFT_Image img = { 0 };
            img.width = w;
            img.height = h;
            img.pixels = calloc((size_t)w * (size_t)h, 1);
            if (!img.pixels || sft_render(&sft, gid, img)) fail("cannot render glyph", path);
            put_mask(&pixels, (const uint8_t *)img.pixels, w, h, bpp);
            free(img.pixels);
        }
    }
    for (size_t i = 0; i < pixels.n; i++) put(b, pixels.p[i]);
    free(pixels.p);
    sft_freefont(sft.font);
}

/* format ids match mg_config.h */
static int format_id(const char *f)
{
    static const char *names[] = { "mono1", "gray4", "gray8", "rgb565", "rgb888", "argb8888" };
    if (!strcmp(f, "rgb565swap")) return 4;
    for (int i = 0; i < 6; i++)
        if (!strcmp(f, names[i])) return i + 1;
    fail("unknown format", f);
    return 0;
}

static void bake_image(buf_t *b, const char *path, const char *kind, const char *format)
{
    unsigned char *rgba;
    unsigned w, h;
    if (lodepng_decode32_file(&rgba, &w, &h, path)) fail("cannot load image", path);
    int fmt = format_id(format), swap = !strcmp(format, "rgb565swap");
    int type = !strcmp(kind, "native") ? 0 : !strcmp(kind, "argb") ? 32 :
               !strcmp(kind, "a1") ? 1 : !strcmp(kind, "a2") ? 2 : !strcmp(kind, "a4") ? 4 :
               !strcmp(kind, "a8") ? 8 : -1;
    if (type < 0) fail("unknown image type", kind);

    put(b, 'M'); put(b, 'I'); put(b, (uint8_t)type); put(b, (uint8_t)fmt);
    put16(b, w); put16(b, h);

    if (type == 32) {
        for (unsigned i = 0; i < w * h; i++) {
            put(b, rgba[i * 4 + 2]); put(b, rgba[i * 4 + 1]); put(b, rgba[i * 4]); put(b, rgba[i * 4 + 3]);
        }
    } else if (type) {
        /* coverage comes from alpha, or from darkness if the PNG is opaque */
        uint8_t *a = (uint8_t *)malloc((size_t)w * h);
        int opaque = 1;
        for (unsigned i = 0; i < w * h; i++)
            if (rgba[i * 4 + 3] != 255) opaque = 0;
        for (unsigned i = 0; i < w * h; i++)
            a[i] = opaque ? (uint8_t)(255 - (rgba[i * 4] * 77 + rgba[i * 4 + 1] * 150 + rgba[i * 4 + 2] * 29) / 256)
                          : rgba[i * 4 + 3];
        put_mask(b, a, (int)w, (int)h, type);
        free(a);
    } else {
        for (unsigned y = 0; y < h; y++) {
            unsigned acc = 0, bits = 0;
            for (unsigned x = 0; x < w; x++) {
                const unsigned char *p = rgba + (y * w + x) * 4;
                unsigned al = p[3];
                /* native images are opaque: flatten onto white */
                unsigned r = (p[0] * al + 255 * (255 - al)) / 255;
                unsigned g = (p[1] * al + 255 * (255 - al)) / 255;
                unsigned bl = (p[2] * al + 255 * (255 - al)) / 255;
                unsigned y8 = (r * 77 + g * 150 + bl * 29) >> 8;
                if (fmt == 1 || fmt == 2) {
                    unsigned n = fmt == 1 ? 1 : 4;
                    acc = (acc << n) | (y8 >> (8 - n));
                    bits += n;
                    if (bits == 8) { put(b, (uint8_t)acc); acc = 0; bits = 0; }
                } else if (fmt == 3) {
                    put(b, (uint8_t)y8);
                } else if (fmt == 4) {
                    unsigned v = ((r >> 3) << 11) | ((g >> 2) << 5) | (bl >> 3);
                    if (swap) v = ((v >> 8) | (v << 8)) & 0xFFFF;
                    put16(b, v);
                } else if (fmt == 5) {
                    put(b, (uint8_t)r); put(b, (uint8_t)g); put(b, (uint8_t)bl);
                } else {
                    put(b, (uint8_t)bl); put(b, (uint8_t)g); put(b, (uint8_t)r); put(b, 255);
                }
            }
            if (bits) put(b, (uint8_t)(acc << (8 - bits)));
        }
    }
    free(rgba);
}

static void write_out(const buf_t *b, const char *name, const char *c_path, const char *bin_path)
{
    FILE *f = fopen(c_path, "w");
    if (!f) fail("cannot write", c_path);
    fprintf(f, "/* generated by mg_bake */\n#include <stdint.h>\nconst uint8_t %s[%zu] = {", name, b->n);
    for (size_t i = 0; i < b->n; i++) fprintf(f, "%s0x%02X,", i % 16 ? "" : "\n    ", b->p[i]);
    fprintf(f, "\n};\n");
    fclose(f);
    if (bin_path) {
        f = fopen(bin_path, "wb");
        if (!f || fwrite(b->p, 1, b->n, f) != b->n) fail("cannot write", bin_path);
        fclose(f);
    }
}

int main(int argc, char **argv)
{
    buf_t b = { 0 };
    if (argc >= 7 && !strcmp(argv[1], "font")) {
        int size = atoi(argv[3]), bpp = atoi(argv[4]);
        if (size < 4 || size > 200 || (bpp != 1 && bpp != 2 && bpp != 4 && bpp != 8)) fail("bad size or bpp", NULL);
        bake_font(&b, argv[2], size, bpp);
        write_out(&b, argv[5], argv[6], argc > 7 ? argv[7] : NULL);
    } else if (argc >= 7 && !strcmp(argv[1], "image")) {
        bake_image(&b, argv[2], argv[3], argv[4]);
        write_out(&b, argv[5], argv[6], argc > 7 ? argv[7] : NULL);
    } else {
        fail("usage: font <ttf> <size> <bpp> <name> <out.c> [bin] | "
             "image <png> <type> <format> <name> <out.c> [bin]", NULL);
    }
    free(b.p);
    return 0;
}
