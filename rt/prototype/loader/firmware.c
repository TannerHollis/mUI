/* The firmware of the loader study. It builds the screen of screens.py in one
 * of three ways, so that the size of each shows what its loader costs:
 *   LOADER=0  direct calls to the core library, with no loader (the floor)
 *   LOADER=1  today's runtime: mui_rt_load_screen() and a MUV1 screen
 *   LOADER=2  the prototype: proto_load() and a MUV2 screen of PROTO_FORMAT */
#include <string.h>

#include "screen.h"
#if LOADER == 1
#include "mui/mui_rt.h"
#else
#include "proto_loader.h"
#endif

static void flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mui_display_flush_done();
}

static void on_ok(mui_obj_t *o, mui_event_t e, void *u) { (void)o; (void)e; (void)u; }

#if LOADER == 0
static mui_style_t g_style[4];

static void style(int i, mui_obj_t *o, mui_color_t accent, mui_color_t text, uint8_t radius, uint8_t border)
{
    g_style[i] = *mui_obj_style(o);
    if (accent) g_style[i].accent = g_style[i].accent_hover = accent;
    if (text) g_style[i].text = text;
    if (radius) g_style[i].radius = radius;
    if (border) { g_style[i].border = border; g_style[i].border_color = 0; }
    mui_obj_set_style(o, &g_style[i]);
}

static mui_obj_t *g_ok;

static mui_obj_t *build(mui_obj_t *parent)
{
    mui_obj_t *root = mui_obj_new(parent, &mui_plain_class, sizeof(mui_obj_t));
    mui_obj_set_size(root, 128, 64);
    mui_obj_t *main = mui_panel_create(root);
    mui_obj_set_pos(main, 0, 0); mui_obj_set_size(main, 128, 64);
    mui_panel_set_color(main, 0x204060);
    style(0, main, 0, 0, 4, 1);
    mui_obj_t *o = mui_label_create(main, "Settings");
    mui_obj_set_pos(o, 2, 2);
    style(1, o, 0, 0xFFFFFF, 0, 0);
    g_ok = mui_button_create(main, "OK");
    mui_obj_set_pos(g_ok, 2, 14); mui_obj_set_size(g_ok, 60, 14);
    mui_obj_set_callback(g_ok, on_ok, NULL);
    style(2, g_ok, 0x00AA00, 0, 0, 0);
    o = mui_button_create(main, "Cancel");
    mui_obj_set_pos(o, 66, 14);
    mui_obj_set_callback(o, on_ok, NULL);
    mui_obj_set_hidden(o, true);
    mui_obj_t *inner = mui_panel_create(main);
    mui_obj_set_pos(inner, 2, 32); mui_obj_set_size(inner, 120, 28);
    mui_panel_set_color(inner, 0x102030);
    o = mui_label_create(inner, "Ready");
    mui_obj_set_pos(o, 2, 2);
    o = mui_label_create(inner, "Idle");
    mui_obj_set_pos(o, 2, 14);
    mui_label_set_align(o, MUI_TEXT_CENTER);
    mui_obj_set_enabled(o, false);
    return root;
}
#elif LOADER == 1
static const mui_rt_tag_t *const tags[] = { &mui_rt_tag_mui, &mui_rt_tag_panel, &mui_rt_tag_label, &mui_rt_tag_button };
static const mui_rt_handler_entry_t table[] = { { "on_ok", on_ok }, { "on_cancel", on_ok } };
#else
static const proto_tag_t *const tags[] = { &proto_tag_mui, &proto_tag_panel, &proto_tag_label, &proto_tag_button };
static const proto_handler_t table[] = { { "on_ok", on_ok }, { "on_cancel", on_ok } };
#if PROTO_FORMAT == 1
#define k_screen k_muv2_1
#else
#define k_screen k_muv2_2
#endif
#endif

int main(void)
{
    mui_display_t d;
    memset(&d, 0, sizeof d);
    d.width = 128; d.height = 64; d.band_lines = 8; d.flush = flush;
    mui_init(&d);
#if LOADER == 0
    mui_obj_t *root = build(mui_screen());
    if (!g_ok) mui_obj_delete(root);
#elif LOADER == 1
    mui_rt_register(tags, sizeof tags / sizeof tags[0]);
    mui_rt_set_handlers(table, 2);
    const mui_asset_t a = MUI_ASSET_MEM(k_muv1);
    mui_rt_doc_t *doc = mui_rt_load_screen(mui_screen(), &a, sizeof k_muv1, NULL);
    if (!mui_rt_find(doc, "ok")) mui_rt_unload(doc);
#else
    proto_register(tags, sizeof tags / sizeof tags[0]);
    proto_set_handlers(table, 2);
    const mui_asset_t a = MUI_ASSET_MEM(k_screen);
    proto_doc_t *doc = proto_load(mui_screen(), &a, sizeof k_screen);
    if (!proto_find(doc, "ok")) proto_unload(doc);
#endif
    for (;;) mui_refresh();
}
