/* SPDX-License-Identifier: Apache-2.0 */
/* Host tool: turns TTF fonts and PNG images into mUI assets, and packs assets
 * into one image for external flash.
 *
 *   mui_bake font <in.ttf> <pixel_size> <bpp 1|2|4|8> <name> <out.c> [out.bin]
 *                 [--ranges <list>] [--kern]
 *   mui_bake image <in.png> <type> <format> <name> <out.c> [out.bin] [--rle]
 *   mui_bake pack <manifest.txt> <out.bin> <out.h> [--align <n>] [--base <addr>]
 *
 * A manifest line holds a name and the path of a .bin file. Put a path that has
 * a space in double quotes. docs/ASSETS.md describes the manifest.
 *
 * Image types: native, native-alpha, a1, a2, a4, a8, argb, p1, p2, p4, p8.
 * <format> is the target MUI_CFG_FORMAT: mono1 gray4 gray8 rgb565 rgb565swap
 * rgb888 argb8888. It matters for native and native-alpha images.
 *
 * <list> holds comma separated ranges: ascii, latin1, a hex code point such as
 * 0x20AC, or a hex range such as 0x2190-0x21FF. The default is ascii.
 *
 * The .bin file holds the same bytes as the C array, for programming into
 * external flash. See docs/ASSETS.md for the file format. */
#define _CRT_SECURE_NO_WARNINGS
#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lodepng.h"
#include "schrift.h"

#define PREFIX 12               /* 'M' kind version flags size32 crc32 */
#define IMG_HEADER 28
#define FONT_FIXED 28
#define MAX_RANGES 16

typedef struct { uint8_t *p; size_t n, cap; } buf_t;

static void fail(const char *msg, const char *what)
{
    fprintf(stderr, "mui_bake: %s %s\n", msg, what ? what : "");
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
static void put_all(buf_t *b, const buf_t *from) { for (size_t i = 0; i < from->n; i++) put(b, from->p[i]); }

static uint32_t crc32_of(const uint8_t *p, size_t n)
{
    uint32_t crc = ~0u;
    while (n--) {
        crc ^= *p++;
        for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

/* Adds the common prefix in front of body, which starts at asset offset PREFIX. */
static void finalize(buf_t *out, char kind, int swapped, const buf_t *body)
{
    put(out, 'M'); put(out, (uint8_t)kind); put(out, 1); put(out, (uint8_t)(swapped ? 1 : 0));
    put32(out, (uint32_t)(PREFIX + body->n));
    put32(out, crc32_of(body->p, body->n));
    put_all(out, body);
}

/* ------------------------------------------------------------------- masks */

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

/* ------------------------------------------------------------------- fonts */

typedef struct { uint32_t first; unsigned count; } range_t;
static range_t ranges[MAX_RANGES];
static int nranges;

static void add_range(uint32_t first, uint32_t last)
{
    if (nranges == MAX_RANGES || last < first || last > 0x10FFFFu) fail("bad range", NULL);
    ranges[nranges].first = first;
    ranges[nranges].count = last - first + 1;
    nranges++;
}

static void parse_ranges(const char *list)
{
    char *copy = strdup(list), *tok = strtok(copy, ",");
    while (tok) {
        if (!strcmp(tok, "ascii")) add_range(32, 126);
        else if (!strcmp(tok, "latin1")) add_range(160, 255);
        else {
            char *end;
            unsigned long a = strtoul(tok, &end, 0), z = a;
            if (end == tok) fail("bad range", tok);
            if (*end == '-') z = strtoul(end + 1, NULL, 0);
            add_range((uint32_t)a, (uint32_t)z);
        }
        tok = strtok(NULL, ",");
    }
    free(copy);
}

static void bake_font(buf_t *out, const char *path, int size, int bpp, int kern)
{
    SFT sft = { 0 };
    SFT_LMetrics line;
    buf_t pixels = { 0 }, glyphs = { 0 }, kerns = { 0 };
    sft.xScale = sft.yScale = size;
    sft.flags = SFT_DOWNWARD_Y;
    sft.font = sft_loadfile(path);
    if (!sft.font || sft_lmetrics(&sft, &line)) fail("cannot load font", path);
    int ascent = (int)(line.ascender + 0.999), height = (int)(line.ascender - line.descender + 0.999);
    if (!nranges) add_range(32, 126);

    unsigned total = 0;
    for (int r = 0; r < nranges; r++) total += ranges[r].count;
    if (total > 65535u) fail("too many glyphs", NULL);

    /* the layout is: prefix, fixed header, ranges, glyph table, kerning, bitmaps */
    unsigned nk = 0;
    SFT_Glyph *ids = (SFT_Glyph *)calloc(total, sizeof *ids);
    int *have = (int *)calloc(total, sizeof *have);
    if (!ids || !have) fail("out of memory", NULL);

    unsigned idx = 0;
    for (int r = 0; r < nranges; r++)
        for (unsigned k = 0; k < ranges[r].count; k++, idx++) {
            uint32_t cp = ranges[r].first + k;
            have[idx] = !sft_lookup(&sft, (SFT_UChar)cp, &ids[idx]);
        }

    /* kerning pairs, sorted by (left, right) glyph index */
    if (kern) {
        for (unsigned l = 0; l < total; l++)
            for (unsigned r = 0; r < total; r++) {
                SFT_Kerning k;
                if (!have[l] || !have[r] || sft_kerning(&sft, ids[l], ids[r], &k)) continue;
                int adj = (int)(k.xShift + (k.xShift < 0 ? -0.5 : 0.5));
                if (!adj) continue;
                if (adj < -127) adj = -127;
                if (adj > 127) adj = 127;
                put16(&kerns, l); put16(&kerns, r); put(&kerns, (uint8_t)(int8_t)adj); put(&kerns, 0);
                nk++;
            }
        if (nk > 65535u) fail("too many kerning pairs", NULL);
    }

    uint32_t table_off = PREFIX + 16 + 8u * (uint32_t)nranges;
    uint32_t kern_off = nk ? table_off + total * 12u : 0;
    uint32_t bitmap_off = table_off + total * 12u + nk * 6u;

    idx = 0;
    for (int r = 0; r < nranges; r++)
        for (unsigned k = 0; k < ranges[r].count; k++, idx++) {
            uint32_t cp = ranges[r].first + k;
            SFT_GMetrics m;
            int w = 0, h = 0, drawable = have[idx] && !sft_gmetrics(&sft, ids[idx], &m);
            if (drawable) { w = m.minWidth; h = m.minHeight; }
            if (cp == ' ') w = h = 0;
            if (w > 255 || h > 255) fail("font size too large", NULL);
            put32(&glyphs, (uint32_t)(bitmap_off + pixels.n));
            put(&glyphs, (uint8_t)w);
            put(&glyphs, (uint8_t)h);
            put(&glyphs, drawable ? (uint8_t)(int8_t)(int)(m.leftSideBearing + (m.leftSideBearing < 0 ? -0.5 : 0.5)) : 0);
            put(&glyphs, drawable ? (uint8_t)(int8_t)(ascent + m.yOffset) : 0);
            put(&glyphs, drawable ? (uint8_t)(m.advanceWidth + 0.5) : 0);
            put(&glyphs, 0); put(&glyphs, 0); put(&glyphs, 0);
            if (w && h) {
                SFT_Image img = { 0 };
                img.width = w;
                img.height = h;
                img.pixels = calloc((size_t)w * (size_t)h, 1);
                if (!img.pixels || sft_render(&sft, ids[idx], img)) fail("cannot render glyph", path);
                put_mask(&pixels, (const uint8_t *)img.pixels, w, h, bpp);
                free(img.pixels);
            }
        }

    buf_t body = { 0 };
    put(&body, (uint8_t)bpp); put(&body, (uint8_t)(nk ? 1 : 0));
    put16(&body, (unsigned)height); put16(&body, (unsigned)ascent);
    put(&body, (uint8_t)nranges); put(&body, 0);
    put16(&body, total); put16(&body, nk); put32(&body, kern_off);
    unsigned base = 0;
    for (int r = 0; r < nranges; r++) {
        put32(&body, ranges[r].first); put16(&body, ranges[r].count); put16(&body, base);
        base += ranges[r].count;
    }
    put_all(&body, &glyphs);
    put_all(&body, &kerns);
    put_all(&body, &pixels);
    finalize(out, 'F', 0, &body);

    free(body.p); free(pixels.p); free(glyphs.p); free(kerns.p); free(ids); free(have);
    sft_freefont(sft.font);
}

/* ------------------------------------------------------------------ images */

/* format ids match mui_config.h */
static int format_id(const char *f)
{
    static const char *names[] = { "mono1", "gray4", "gray8", "rgb565", "rgb888", "argb8888" };
    if (!strcmp(f, "rgb565swap")) return 4;
    for (int i = 0; i < 6; i++)
        if (!strcmp(f, names[i])) return i + 1;
    fail("unknown format", f);
    return 0;
}

/* Writes one row of w pixels in the target format. Opaque images are flattened
 * onto white; images with an alpha plane keep their color as it is. */
static void put_native_row(buf_t *b, const unsigned char *rgba, unsigned y, unsigned w, int fmt, int swap, int flatten)
{
    unsigned acc = 0, bits = 0;
    for (unsigned x = 0; x < w; x++) {
        const unsigned char *p = rgba + (y * w + x) * 4;
        unsigned al = flatten ? p[3] : 255;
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

typedef struct { uint32_t rgb; unsigned count; } color_count_t;

static int by_count(const void *a, const void *b)
{
    const color_count_t *x = (const color_count_t *)a, *y = (const color_count_t *)b;
    return x->count < y->count ? 1 : x->count > y->count ? -1 : 0;
}

/* Builds a palette of the most used colors, and maps every pixel to the
 * nearest entry. If the image has transparent pixels, the last index is
 * reserved for them. Returns the number of palette entries. */
static unsigned make_palette(const unsigned char *rgba, unsigned w, unsigned h, int ibpp,
                             uint32_t *pal, uint8_t *indices, int *transparent)
{
    unsigned n = w * h, limit = 1u << ibpp, ncolors = 0;
    color_count_t *list = (color_count_t *)calloc(n ? n : 1, sizeof *list);
    if (!list) fail("out of memory", NULL);
    *transparent = 0;
    for (unsigned i = 0; i < n; i++) {
        if (rgba[i * 4 + 3] < 128) { *transparent = 1; continue; }
        uint32_t c = ((uint32_t)rgba[i * 4] << 16) | ((uint32_t)rgba[i * 4 + 1] << 8) | rgba[i * 4 + 2];
        unsigned k = 0;
        while (k < ncolors && list[k].rgb != c) k++;
        if (k == ncolors) list[ncolors++].rgb = c;
        list[k].count++;
    }
    qsort(list, ncolors, sizeof *list, by_count);
    unsigned keep = limit - (unsigned)*transparent;
    if (ncolors > keep) ncolors = keep;
    if (!ncolors) { list[0].rgb = 0; ncolors = 1; }
    for (unsigned k = 0; k < ncolors; k++) pal[k] = list[k].rgb;
    unsigned entries = ncolors + (unsigned)*transparent;
    for (unsigned i = 0; i < n; i++) {
        if (rgba[i * 4 + 3] < 128) { indices[i] = (uint8_t)(entries - 1); continue; }
        int best = 0;
        long bestd = -1;
        for (unsigned k = 0; k < ncolors; k++) {
            long dr = (long)rgba[i * 4] - (long)((pal[k] >> 16) & 255u);
            long dg = (long)rgba[i * 4 + 1] - (long)((pal[k] >> 8) & 255u);
            long db = (long)rgba[i * 4 + 2] - (long)(pal[k] & 255u);
            long d = dr * dr + dg * dg + db * db;
            if (bestd < 0 || d < bestd) { bestd = d; best = (int)k; }
        }
        indices[i] = (uint8_t)best;
    }
    if (*transparent) pal[entries - 1] = 0;
    free(list);
    return entries;
}

/* Run-length coding: a control byte below 128 is followed by that many plus
 * one literal bytes. A control byte of 128 or more is followed by one byte that
 * repeats (control - 125) times. */
static void rle_encode(buf_t *out, const uint8_t *in, size_t n)
{
    size_t i = 0;
    while (i < n) {
        size_t run = 1;
        while (i + run < n && in[i + run] == in[i] && run < 130) run++;
        if (run >= 3) {
            put(out, (uint8_t)(run + 125));
            put(out, in[i]);
            i += run;
        } else {
            size_t start = i, len = 0;
            while (i < n && len < 128) {
                if (i + 2 < n && in[i] == in[i + 1] && in[i] == in[i + 2]) break;
                i++;
                len++;
            }
            put(out, (uint8_t)(len - 1));
            for (size_t k = 0; k < len; k++) put(out, in[start + k]);
        }
    }
}

static void bake_image(buf_t *out, const char *path, const char *kind, const char *format, int rle)
{
    unsigned char *rgba;
    unsigned w, h;
    if (lodepng_decode32_file(&rgba, &w, &h, path)) fail("cannot load image", path);
    int fmt = format_id(format), swap = !strcmp(format, "rgb565swap");
    int type = -1, ibpp = 0;
    if (!strcmp(kind, "native")) type = 0;
    else if (!strcmp(kind, "native-alpha")) type = 33;
    else if (!strcmp(kind, "argb")) type = 32;
    else if (!strcmp(kind, "a1")) type = 1;
    else if (!strcmp(kind, "a2")) type = 2;
    else if (!strcmp(kind, "a4")) type = 4;
    else if (!strcmp(kind, "a8")) type = 8;
    else if (kind[0] == 'p' && (kind[1] == '1' || kind[1] == '2' || kind[1] == '4' || kind[1] == '8') && !kind[2]) {
        ibpp = kind[1] - '0';
        type = 0x40 | ibpp;
    }
    if (type < 0) fail("unknown image type", kind);
    int native = type == 0 || type == 33;

    buf_t payload = { 0 }, palette = { 0 };
    int has_t = 0;
    unsigned pal_count = 0;
    uint8_t tindex = 0;

    if (type == 32) {
        for (unsigned i = 0; i < w * h; i++) {
            put(&payload, rgba[i * 4 + 2]); put(&payload, rgba[i * 4 + 1]);
            put(&payload, rgba[i * 4]); put(&payload, rgba[i * 4 + 3]);
        }
    } else if (type == 33) {
        /* each row: the pixels in the target format, then one alpha byte per pixel */
        for (unsigned y = 0; y < h; y++) {
            put_native_row(&payload, rgba, y, w, fmt, swap, 0);
            for (unsigned x = 0; x < w; x++) put(&payload, rgba[(y * w + x) * 4 + 3]);
        }
    } else if (type == 0) {
        for (unsigned y = 0; y < h; y++) put_native_row(&payload, rgba, y, w, fmt, swap, 1);
    } else if (ibpp) {
        uint32_t pal[256];
        uint8_t *idx = (uint8_t *)malloc((size_t)w * h);
        if (!idx) fail("out of memory", NULL);
        pal_count = make_palette(rgba, w, h, ibpp, pal, idx, &has_t);
        if (has_t) tindex = (uint8_t)(pal_count - 1);
        for (unsigned k = 0; k < pal_count; k++) put32(&palette, pal[k]);
        /* pack the indices like a mask, but without scaling them */
        for (unsigned y = 0; y < h; y++) {
            unsigned acc = 0, bits = 0;
            for (unsigned x = 0; x < w; x++) {
                acc = (acc << ibpp) | idx[y * w + x];
                bits += (unsigned)ibpp;
                if (bits == 8) { put(&payload, (uint8_t)acc); acc = 0; bits = 0; }
            }
            if (bits) put(&payload, (uint8_t)(acc << (8 - bits)));
        }
        free(idx);
    } else {
        /* coverage comes from alpha, or from darkness if the PNG is opaque */
        uint8_t *a = (uint8_t *)malloc((size_t)w * h);
        int opaque = 1;
        if (!a) fail("out of memory", NULL);
        for (unsigned i = 0; i < w * h; i++)
            if (rgba[i * 4 + 3] != 255) opaque = 0;
        for (unsigned i = 0; i < w * h; i++)
            a[i] = opaque ? (uint8_t)(255 - (rgba[i * 4] * 77 + rgba[i * 4 + 1] * 150 + rgba[i * 4 + 2] * 29) / 256)
                          : rgba[i * 4 + 3];
        put_mask(&payload, a, (int)w, (int)h, type);
        free(a);
    }

    buf_t packed = { 0 };
    if (rle) rle_encode(&packed, payload.p, payload.n);
    const buf_t *data = rle ? &packed : &payload;

    buf_t body = { 0 };
    put(&body, (uint8_t)type); put(&body, (uint8_t)fmt);
    put16(&body, w); put16(&body, h);
    put(&body, (uint8_t)((rle ? 1 : 0) | (has_t ? 2 : 0)));
    put(&body, (uint8_t)(pal_count ? pal_count - 1 : 0));
    put(&body, tindex);
    put(&body, 0); put(&body, 0); put(&body, 0);
    put32(&body, (uint32_t)data->n);
    put_all(&body, &palette);
    put_all(&body, data);
    finalize(out, 'I', native && fmt == 4 && swap, &body);

    /* what drawing takes, in whole 8-byte blocks, as the library counts it */
    unsigned rows = rle ? (unsigned)((payload.n / h + 7) & ~(size_t)7) : 0, colors = (pal_count * 4 + 7) & ~7u;
    printf("%s: %u x %u, %u bytes. Drawing it takes %u bytes of memory.images", path, w, h, (unsigned)out->n, rows);
    if (pal_count) printf(", and %u more from external storage", colors);
    printf(". Scaled, it takes one row at the scaled width more.\n");

    free(rgba); free(payload.p); free(palette.p); free(packed.p); free(body.p);
}

/* -------------------------------------------------------------------- pack */

static unsigned char *read_file(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    if (!f) fail("cannot read", path);
    fseek(f, 0, SEEK_END);
    long len = ftell(f);
    fseek(f, 0, SEEK_SET);
    unsigned char *p = (unsigned char *)malloc(len > 0 ? (size_t)len : 1);
    if (!p || fread(p, 1, (size_t)len, f) != (size_t)len) fail("cannot read", path);
    fclose(f);
    *n = (size_t)len;
    return p;
}

/* Reports a problem with one manifest line and stops. */
static void manifest_fail(const char *manifest, int line_no, const char *msg)
{
    fprintf(stderr, "mui_bake: %s line %d: %s\n", manifest, line_no, msg);
    exit(1);
}

/* Splits one manifest line into a name and a path. A line holds a name, white
 * space, and a path. A path with a space goes in double quotes. A # outside
 * quotes starts a comment. Returns 0 for a blank line and 1 for an entry. */
static int manifest_line(const char *manifest, int line_no, char *s, char **name, char **path)
{
    while (*s == ' ' || *s == '\t') s++;
    if (!*s || *s == '#' || *s == '\r' || *s == '\n') return 0;

    *name = s;
    while (*s && !isspace((unsigned char)*s) && *s != '#') {
        if (!isalnum((unsigned char)*s) && *s != '_')
            manifest_fail(manifest, line_no, "a name can hold only letters, digits, and underscores");
        s++;
    }
    if (*s != ' ' && *s != '\t') manifest_fail(manifest, line_no, "expected a name and then a file path");
    *s++ = 0;
    while (*s == ' ' || *s == '\t') s++;

    if (*s == '"') {
        *path = ++s;
        while (*s && *s != '"' && *s != '\r' && *s != '\n') s++;
        if (*s != '"') manifest_fail(manifest, line_no, "a quoted path has no closing quote");
    } else {
        *path = s;
        while (*s && !isspace((unsigned char)*s) && *s != '#') s++;
    }
    char *end = s;
    if (*s && *s != '#') s++;
    while (*s == ' ' || *s == '\t' || *s == '\r' || *s == '\n') s++;
    if (*s && *s != '#')
        manifest_fail(manifest, line_no, "unexpected text after the path; put a path that has a space in double quotes");
    *end = 0;
    if (!**path) manifest_fail(manifest, line_no, "expected a name and then a file path");
    return 1;
}

/* Manifest: one "<name> <file.bin>" entry per line. See manifest_line(). */
static void pack(const char *manifest, const char *out_bin, const char *out_h, unsigned align, uint32_t base)
{
    FILE *m = fopen(manifest, "r"), *h = fopen(out_h, "w"), *bin = fopen(out_bin, "wb");
    char line[2048];
    uint32_t pos = 0;
    int line_no = 0;
    if (!m) fail("cannot read", manifest);
    if (!h || !bin) fail("cannot write", out_h);
    fprintf(h, "/* SPDX-License-Identifier: Apache-2.0 */\n/* generated by mui_bake pack. Flash base address 0x%08X. */\n#ifndef MUI_ASSETS_H\n#define MUI_ASSETS_H\n\n", base);
    while (fgets(line, sizeof line, m)) {
        char *name, *path, *s = line;
        line_no++;
        if (strlen(line) == sizeof line - 1 && line[sizeof line - 2] != '\n')
            manifest_fail(manifest, line_no, "the line is too long");
        if (line_no == 1 && !strncmp(s, "\xEF\xBB\xBF", 3)) s += 3;     /* UTF-8 byte order mark */
        if (!manifest_line(manifest, line_no, s, &name, &path)) continue;
        size_t n;
        unsigned char *data = read_file(path, &n);
        if (n < PREFIX || data[0] != 'M' || (data[1] != 'I' && data[1] != 'F') || data[2] != 1)
            fail("not an mUI asset:", path);
        uint32_t size = (uint32_t)data[4] | ((uint32_t)data[5] << 8) | ((uint32_t)data[6] << 16) | ((uint32_t)data[7] << 24);
        if (size != n) fail("size in header does not match the file:", path);
        while (pos % align) { fputc(0, bin); pos++; }
        for (char *c = name; *c; c++) *c = (char)toupper((unsigned char)*c);
        fprintf(h, "#define MUI_ASSET_%s_ADDR 0x%08Xu\n#define MUI_ASSET_%s_SIZE %uu\n", name, base + pos, name, size);
        printf("%-24s 0x%08X %6u bytes\n", name, base + pos, size);
        fwrite(data, 1, n, bin);
        pos += (uint32_t)n;
        free(data);
    }
    fprintf(h, "\n#define MUI_ASSETS_TOTAL_SIZE %uu\n\n#endif\n", pos);
    fclose(m); fclose(h); fclose(bin);
}

/* ------------------------------------------------------------------- output */

static void write_out(const buf_t *b, const char *name, const char *c_path, const char *bin_path)
{
    FILE *f = fopen(c_path, "w");
    if (!f) fail("cannot write", c_path);
    fprintf(f, "/* generated by mui_bake. The data keeps the license of the font or image it came from. */\n#include <stdint.h>\nconst uint8_t %s[%zu] = {", name, b->n);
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
    const char *pos[16];
    int npos = 0, kern = 0, rle = 0;
    unsigned align = 4;
    uint32_t base = 0;
    buf_t b = { 0 };

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--kern")) kern = 1;
        else if (!strcmp(argv[i], "--rle")) rle = 1;
        else if (!strcmp(argv[i], "--ranges") && i + 1 < argc) parse_ranges(argv[++i]);
        else if (!strcmp(argv[i], "--align") && i + 1 < argc) align = (unsigned)strtoul(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--base") && i + 1 < argc) base = (uint32_t)strtoul(argv[++i], NULL, 0);
        else if (npos < 16) pos[npos++] = argv[i];
    }
    if (!align) align = 1;

    if (npos >= 6 && !strcmp(pos[0], "font")) {
        int size = atoi(pos[2]), bpp = atoi(pos[3]);
        if (size < 4 || size > 200 || (bpp != 1 && bpp != 2 && bpp != 4 && bpp != 8)) fail("bad size or bpp", NULL);
        bake_font(&b, pos[1], size, bpp, kern);
        write_out(&b, pos[4], pos[5], npos > 6 ? pos[6] : NULL);
    } else if (npos >= 6 && !strcmp(pos[0], "image")) {
        bake_image(&b, pos[1], pos[2], pos[3], rle);
        write_out(&b, pos[4], pos[5], npos > 6 ? pos[6] : NULL);
    } else if (npos == 4 && !strcmp(pos[0], "pack")) {
        pack(pos[1], pos[2], pos[3], align, base);
    } else {
        fail("usage: font <ttf> <size> <bpp> <name> <out.c> [bin] [--ranges list] [--kern] | "
             "image <png> <type> <format> <name> <out.c> [bin] [--rle] | "
             "pack <manifest> <out.bin> <out.h> [--align n] [--base addr]", NULL);
    }
    free(b.p);
    return 0;
}
