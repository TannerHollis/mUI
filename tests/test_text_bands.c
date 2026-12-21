/* SPDX-License-Identifier: Apache-2.0 */
/* Text looks the same however the screen is cut into bands and areas, also when
 * letters reach outside their line. Built for every pixel format. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../src/mui_internal.h"

extern const uint8_t test_wide[];

#define W 64
#define H 48
static uint8_t panel[MUI_STRIDE(W) * H], whole[MUI_STRIDE(W) * H];
static int failures, shown;

static void flush(void *c, const mui_rect_t *a, const uint8_t *p, uint32_t len)
{
    (void)c; (void)len;
    for (int y = 0; y < a->h; y++)
        memcpy(panel + (a->y + y) * MUI_STRIDE(W) + (uint32_t)a->x * MUI_BPP / 8, p + y * MUI_STRIDE(a->w), MUI_STRIDE(a->w));
    mui_display_flush_done();
}

static void *give(size_t n, uint8_t kind, void *c) { (void)kind; (void)c; return malloc(n); }
static void take(void *p, uint8_t kind, void *c) { (void)kind; (void)c; free(p); }

/* A font of two letters that reach outside their line on every side. The line is
 * 10 pixels high. 'a' starts 5 rows above it and 4 columns to the left of the pen.
 * 'b' ends 9 rows below it. */
#define GLYPHS 36u
#define BITMAPS (GLYPHS + 24u)
static uint8_t tall[BITMAPS + 3 * 9 + 5 * 16];
static void make_font(void)
{
    static const uint8_t head[GLYPHS] = { 'M', 'F', 1, [12] = 4, [14] = 10, [16] = 8, [18] = 1, [20] = 2, [28] = 'a', [32] = 2 };
    static const uint8_t glyphs[24] = { BITMAPS, 0, 0, 0, 6, 9, (uint8_t)-4, (uint8_t)-5, 6, 0, 0, 0,
                                        BITMAPS + 27, 0, 0, 0, 9, 16, 1, 3, 7, 0, 0, 0 };
    memcpy(tall, head, sizeof head);
    tall[2] = test_wide[2];             /* the version of the format */
    memcpy(tall + GLYPHS, glyphs, sizeof glyphs);
    for (size_t i = BITMAPS; i < sizeof tall; i++) tall[i] = (uint8_t)(0x88u | i * 37u);
}

static const mui_font_t wide_font = MUI_FONT_MEM(test_wide), tall_font = MUI_FONT_MEM(tall);
static const mui_font_t *font;
static const char *text;

/* A widget of the application that draws text without a box */
static void draw_plain(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    (void)o; (void)r;
    for (int y = 0; y < 2; y++) mui_draw_text(c, 6, (int16_t)(8 + y * 17), font, text, MUI_RGB(0, 0, 0));
    mui_draw_text(c, -9, 34, font, text, MUI_RGB(0, 0, 0));
}
static const mui_class_t plain = { .draw = draw_plain };

static void scene_plain(void) { mui_obj_set_size(mui_obj_new(mui_screen(), &plain, sizeof(mui_obj_t)), W, H); }

static void scene_label(void)
{
    mui_obj_t *o = mui_label_create(mui_screen(), "ab ba bb aa ab ba");
    if (font == &wide_font) mui_label_set_text(o, "gypj \xC3\x85g Qjg y, gypj");
    mui_label_set_wrap(o, MUI_WRAP_WORDS);
    mui_obj_set_pos(o, 5, 6);
    mui_obj_set_size(o, 50, 40);
}

static void scene_button(void)
{
    mui_obj_t *o = mui_button_create(mui_screen(), text);
    mui_obj_set_pos(o, 3, 4);
    mui_obj_set_size(o, 58, 41);
}

static void scene_area(void)
{
    mui_obj_t *o = mui_textarea_create(mui_screen(), 64);
    mui_obj_set_pos(o, 2, 2);
    mui_obj_set_size(o, 60, 44);
    mui_textarea_set(o, font == &wide_font ? "gyp\n\xC3\x85jg\nyyj\ngjp\nq" : "ab\nba\nbb\nab\nba\naa\nb");
#if MUI_USE_STYLES
    mui_textarea_set_spacing(o, 0, -3);
#endif
    mui_textarea_set_caret(o, 9);
}

static void check(const char *what, int a, int b)
{
    if (!memcmp(panel, whole, sizeof whole)) return;
    failures++;
    if (shown++ < 2) printf("FAIL %s: the picture differs for %d, %d\n", what, a, b);
}

static void open_screen(int lines, void (*scene)(void))
{
    mui_display_t d = { 0 };
    d.width = W; d.height = H; d.band_lines = (uint16_t)lines; d.flush = flush;
    if (!mui_init(&d)) { puts("FAIL mui_init"); exit(1); }
    mui_style()->font = font;
    scene();
    mui_refresh();
}

static void run(const char *name, void (*scene)(void))
{
    shown = 0;
    open_screen(H, scene);
    memcpy(whole, panel, sizeof whole);
    /* every column, as the first or the last one of the area to draw */
    for (int x = 0; x < W; x++)
        for (int side = 0; side < 2; side++) {
            memset(panel, 0x55, sizeof panel);
            mui_invalidate(side ? mui_rect(x, 0, W - x, H) : mui_rect(0, 0, x, H));
            mui_refresh();
            mui_invalidate(side ? mui_rect(0, 0, x, H) : mui_rect(x, 0, W - x, H));
            mui_refresh();
            check(name, side, x);
        }
    mui_deinit();
    /* every band height, from every row */
    for (int lines = 1; lines <= H; lines++) {
        open_screen(lines, scene);
        check(name, lines, 0);
        for (int y = 1; y < H; y++) {
            memset(panel + y * MUI_STRIDE(W), 0x55, (size_t)(H - y) * MUI_STRIDE(W));
            mui_invalidate(mui_rect(0, y, W, H - y));
            mui_refresh();
            check(name, lines, y);
        }
        mui_deinit();
    }
}

int main(void)
{
    make_font();
    mui_set_allocator(give, take, NULL);
    for (int i = 0; i < 2; i++) {
        font = i ? &tall_font : &wide_font;
        text = i ? "abbaab" : "gjjypQjg";
        run(i ? "text, tall" : "text", scene_plain);
        run(i ? "button, tall" : "button", scene_button);
        run(i ? "label, tall" : "label", scene_label);
        run(i ? "textarea, tall" : "textarea", scene_area);
        /* the width doesn't depend on what shows */
        mui_canvas_t c = { .surf = { .pixels = panel, .stride = MUI_STRIDE(W), .w = W, .h = H }, .clip = { 0, 0, 9, H } };
        const int16_t in = mui_draw_text(&c, 0, 0, font, text, 0), out = mui_draw_text(&c, 0, 500, font, text, 0);
        if (in != mui_text_width(font, text) || in != out) { printf("FAIL widths: %d and %d\n", in, out); failures++; }
    }
    if (failures) printf("%d failures\n", failures);
    return failures != 0;
}
