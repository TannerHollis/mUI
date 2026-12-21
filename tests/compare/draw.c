/* SPDX-License-Identifier: Apache-2.0 */
/* Calls the drawing functions with random values, and prints a checksum of the
 * pixels. The build makes this program twice, with the library as it is and with
 * an older one, and the outputs must match. See run.cmake.
 *
 *     draw <seed> <calls> <print every> */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mui_internal.h"

extern const uint8_t test_font[], test_wide[], test_image[], test_rle[], test_alpha[], test_pal4[], test_pal8r[],
                     test_argb[], test_mask[];
extern const size_t test_font_size, test_wide_size, test_image_size, test_rle_size, test_alpha_size, test_pal4_size,
                    test_pal8r_size, test_argb_size, test_mask_size;

#define W 90
#define H 60
static uint8_t pixels[MUI_STRIDE(W + 8) * H + 8];   /* with a margin, which must stay as it is */
static uint8_t ext[1u << 19];
static uint32_t ext_used, rng;
static uint64_t sum = 1;

static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static int pick(int n) { return (int)(rnd() % (uint32_t)n); }
static int range(int lo, int hi) { return lo + pick(hi - lo + 1); }
static uint8_t byte(int n) { return (uint8_t)pick(n); }
static int16_t coord(int lo, int hi) { return (int16_t)range(lo, hi); }
static void add(uint32_t v) { sum = (sum ^ v) * 1099511628211ull; }

static void *give(size_t n, uint8_t kind, void *c) { (void)kind; (void)c; return malloc(n); }
static void take(void *p, uint8_t kind, void *c) { (void)kind; (void)c; free(p); }

static struct { bool on; uint32_t addr, len; void *dst; } rx;
static void read_async(void *c, uint32_t addr, void *dst, uint32_t len) { (void)c; rx.on = true; rx.addr = addr; rx.dst = dst; rx.len = len; }
static void idle(void *c)
{
    (void)c;
    if (!rx.on) return;
    rx.on = false;
    memcpy(rx.dst, ext + rx.addr, rx.len);
    mui_storage_read_done();
}

/* Copies an asset to the external storage, and returns its address */
static uint32_t store(const uint8_t *data, size_t size)
{
    const uint32_t at = ext_used;
    if (at + size > sizeof ext) { puts("the storage is too small"); exit(1); }
    memcpy(ext + at, data, size);
    ext_used += (uint32_t)((size + 7u) & ~(size_t)7u);
    return at;
}

static mui_image_t images[14];
static mui_font_t fonts[4];
static const char *const texts[] = { "", "Hello, gypj", "a\nbb ccc dddd eeeee", "AVAWA To.",
                                     "\xC3\xA9\xE2\x82\xAC long words wrapping_and_breaking here" };

static void load(void)
{
    const struct { const uint8_t *data; size_t size; } all[] = {
        { test_image, test_image_size }, { test_rle, test_rle_size }, { test_alpha, test_alpha_size }, { test_pal4, test_pal4_size },
        { test_pal8r, test_pal8r_size }, { test_argb, test_argb_size }, { test_mask, test_mask_size } };
    for (int i = 0; i < 7; i++) {
        images[2 * i] = (mui_image_t)MUI_IMAGE_MEM(all[i].data);
        images[2 * i + 1] = (mui_image_t)MUI_IMAGE_EXT(store(all[i].data, all[i].size));
    }
    fonts[0] = (mui_font_t)MUI_FONT_MEM(test_font);
    fonts[1] = (mui_font_t)MUI_FONT_EXT(store(test_font, test_font_size));
    fonts[2] = (mui_font_t)MUI_FONT_MEM(test_wide);
    fonts[3] = (mui_font_t)MUI_FONT_EXT(store(test_wide, test_wide_size));
}

/* A canvas somewhere on the screen, often with a smaller clip */
static mui_canvas_t canvas(void)
{
    mui_canvas_t c;
    c.surf.pixels = pixels;
    c.surf.w = W;
    c.surf.h = H;
    c.surf.stride = MUI_STRIDE(W + (pick(2) ? 8 : 0));
    c.ox = coord(-20, 20);
    c.oy = coord(-20, 20);
    c.clip = mui_rect(c.ox, c.oy, W, H);
    if (pick(2)) {
        const int x = pick(60), y = pick(40), w = 1 + pick(50), h = 1 + pick(40);
        mui_rect_t r = mui_rect(c.ox + x, c.oy + y, w, h);
        mui_rect_intersect(&r, c.clip);
        c.clip = r;
    }
    return c;
}

static void draw_box(mui_canvas_t *c, mui_rect_t r, mui_color_t color)
{
    mui_style_t s = *mui_style();
    s.radius = byte(30);
#if MUI_USE_STYLES
    s.corners = byte(16);
    s.border = byte(6);
    s.border_color = rnd() & 0xFFFFFFu;
    s.gradient = pick(2) != 0;
    s.gradient_to = rnd() & 0xFFFFFFu;
    s.shadow = byte(12);
    s.shadow_dx = (int8_t)range(-6, 6);
    s.shadow_dy = (int8_t)range(-6, 6);
    s.shadow_alpha = byte(256);
    s.shadow_color = rnd() & 0xFFFFFFu;
#endif
    mui_draw_box(c, r, &s, color);
}

static void step(void)
{
    mui_canvas_t c = canvas();
#if MUI_USE_OPACITY
    mui_set_draw_alpha((uint8_t)(pick(3) ? 255 : pick(256)));
#endif
#if MUI_USE_STYLES
    mui_text_spacing_t gap = { 0, 0 };
    if (!pick(4)) { gap.letter = (int8_t)range(-3, 6); gap.line = (int8_t)range(-3, 6); }
    mui_set_text_spacing(gap);
#endif
    const int16_t x = coord(-30, 90), y = coord(-30, 70), w = coord(-2, 90), h = coord(-2, 70);
    const mui_rect_t r = mui_rect(x, y, w, h);
    const mui_color_t color = rnd() & 0xFFFFFFu, other = rnd() & 0xFFFFFFu;
    const mui_image_t *image = &images[pick(14)];
    const mui_font_t *font = &fonts[pick(4)];
    const char *text = texts[pick(5)], *end, *next;
    const mui_corners_t k = { byte(30), byte(30), byte(30), byte(30) };
    const int a = pick(256), b = pick(16), dx = range(-9, 9), dy = range(-9, 9);
    switch (pick(21)) {
    case 0: mui_draw_fill(&c, r, color); break;
    case 1: mui_draw_frame(&c, r, color); break;
    case 2: mui_draw_round(&c, r, (int16_t)(b * 3 - 2), color); break;
    case 3: mui_draw_corners(&c, r, k, color); break;
    case 4: mui_draw_border(&c, r, k, (uint8_t)b, color); break;
    case 5: mui_draw_gradient(&c, r, k, color, other); break;
    case 6: mui_draw_shadow(&c, r, k.tl, (uint8_t)b, (int8_t)dx, (int8_t)dy, color, (uint8_t)a); break;
    case 7: mui_draw_line(&c, x, y, w, h, color); break;
    case 8: mui_draw_arrow(&c, r, b % 4, color); break;
    case 9: case 10: mui_draw_image(&c, x, y, image, color); break;
    case 11: case 12: mui_draw_image_scaled(&c, x, y, image, color, (uint8_t)(b % 5)); break;
    case 13: { const mui_insets_t in = { byte(8), byte(8), byte(8), byte(8) }; mui_draw_image_nine(&c, r, image, in, color); break; }
    case 14: mui_draw_image_tiled(&c, r, image, color); break;
    case 15: mui_draw_image_part(&c, x, y, image, mui_rect(b, a % 10, a % 23, 1 + a % 19), color); break;
    case 16: add((uint32_t)mui_draw_text(&c, x, y, font, text, color)); add((uint32_t)mui_text_width(font, text)); break;
    case 17: add((uint32_t)mui_draw_text_n(&c, x, y, font, text, (size_t)b, color)); add((uint32_t)mui_text_width_n(font, text, (size_t)b)); break;
    case 18: add((uint32_t)mui_draw_text_box(&c, r, font, text, color, (mui_text_align_t)(a % 3), (mui_wrap_t)(b % 3)));
             add((uint32_t)mui_text_box_height(font, text, w)); break;
    case 19: draw_box(&c, r, color); break;
    case 20: mui_draw_arc(&c, r, (int16_t)(a + b * 7), (int16_t)(pick(361)), (uint8_t)(b + 4), color);
             add((uint32_t)mui_text_line(font, text, w, &end, &next)); add((uint32_t)(end - text)); add((uint32_t)(next - text)); break;
    default: break;
    }
#if MUI_USE_IMG_RLE
    if (pick(30) == 0) mui_rle_forget();
#endif
}

int main(int argc, char **argv)
{
    if (argc < 4) return 2;
    const int calls = atoi(argv[2]), every = atoi(argv[3]);
    rng = (uint32_t)atoi(argv[1]) * 2654435761u + 7u;
    mui_set_allocator(give, take, NULL);
    load();
    const mui_storage_t s = { .read_async = read_async, .idle = idle };
    if (!mui_storage_init(&s, NULL, 700)) { puts("no storage"); return 1; }
    for (int i = 0; i < calls; i++) {
        if (i % 40 == 0) for (size_t k = 0; k < sizeof pixels; k++) pixels[k] = (uint8_t)rnd();
        step();
        for (size_t k = 0; k < sizeof pixels; k++) add(pixels[k]);
        if ((i + 1) % every == 0) printf("call %d: %016llx\n", i, (unsigned long long)sum);
    }
    mui_deinit();
    return 0;
}
