/* Checks on the host that the prototype builds the same tree as today's
 * loader: the same classes, rectangles, flags, styles, ids, and handlers.
 * Build it with the core library, the runtime, proto_loader.c, and the
 * screen.h of screens.py. Prints each difference, and returns 0 when there
 * is none. */
#include <stdio.h>
#include <string.h>

#include "screen.h"
#include "mui/mui_rt.h"
#include "proto_loader.h"

#if PROTO_FORMAT == 1
#define k_screen k_muv2_1
#else
#define k_screen k_muv2_2
#endif

static int g_clicks, g_diffs;

static void flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mui_display_flush_done();
}

static void on_ok(mui_obj_t *o, mui_event_t e, void *u) { (void)o; (void)e; (void)u; g_clicks++; }

static void differs(const char *what, int depth, long a, long b)
{
    if (a == b) return;
    printf("depth %d: %s is %ld today and %ld in the prototype\n", depth, what, a, b);
    g_diffs++;
}

static void compare(const mui_obj_t *a, const mui_obj_t *b, int depth)
{
    for (; a || b; a = a ? a->next : NULL, b = b ? b->next : NULL) {
        if (!a || !b) { differs("the number of children", depth, a != NULL, b != NULL); return; }
        differs("the class", depth, (long)(a->cls == b->cls), 1);
        differs("x", depth, a->rect.x, b->rect.x);
        differs("y", depth, a->rect.y, b->rect.y);
        differs("w", depth, a->rect.w, b->rect.w);
        differs("h", depth, a->rect.h, b->rect.h);
        differs("the flags", depth, a->flags, b->flags);
        differs("a callback", depth, a->cb != NULL, b->cb != NULL);
        const mui_style_t *sa = mui_obj_style(a), *sb = mui_obj_style(b);
        differs("accent", depth, (long)sa->accent, (long)sb->accent);
        differs("text", depth, (long)sa->text, (long)sb->text);
        differs("surface", depth, (long)sa->surface, (long)sb->surface);
        differs("radius", depth, sa->radius, sb->radius);
#if MUI_CFG_BORDER
        differs("border", depth, sa->border, sb->border);
        differs("border_color", depth, (long)sa->border_color, (long)sb->border_color);
#endif
        if (a->cb && b->cb) {                           /* a click reaches the same handler */
            int before = g_clicks;
            a->cb((mui_obj_t *)a, MUI_EV_CLICKED, a->user);
            int today = g_clicks - before;
            b->cb((mui_obj_t *)b, MUI_EV_CLICKED, b->user);
            differs("the clicks", depth, today, g_clicks - before - today);
        }
        compare(a->child, b->child, depth + 1);
    }
}

int main(void)
{
    static const mui_rt_tag_t *const tags[] = { &mui_rt_tag_mui, &mui_rt_tag_panel, &mui_rt_tag_label, &mui_rt_tag_button };
    static const mui_rt_handler_entry_t table[] = { { "on_ok", on_ok }, { "on_cancel", on_ok } };
    static const proto_tag_t *const ptags[] = { &proto_tag_mui, &proto_tag_panel, &proto_tag_label, &proto_tag_button };
    static const proto_handler_t ptable[] = { { "on_ok", on_ok }, { "on_cancel", on_ok } };
    mui_display_t d;
    memset(&d, 0, sizeof d);
    d.width = 128; d.height = 64; d.band_lines = 8; d.flush = flush;
    mui_init(&d);
    mui_rt_register(tags, 4);
    mui_rt_set_handlers(table, 2);
    proto_register(ptags, 4);
    proto_set_handlers(ptable, 2);

    const mui_asset_t a = MUI_ASSET_MEM(k_muv1), b = MUI_ASSET_MEM(k_screen);
    mui_rt_error_t error;
    mui_rt_doc_t *today = mui_rt_load_screen(mui_screen(), &a, sizeof k_muv1, &error);
    proto_doc_t *proto = proto_load(mui_screen(), &b, sizeof k_screen);
    if (!today || !proto) { printf("a load failed: today %p (%s), prototype %p\n", (void *)today, mui_rt_error_text(&error), (void *)proto); return 1; }
    /* the two documents' roots are the first two children of the screen */
    const mui_obj_t *ra = mui_screen()->child, *rb = ra->next;
    compare(ra->child, rb->child, 1);
    const char *ids[] = { "main", "title", "ok", "cancel", "status" };
    for (int i = 0; i < 5; i++) {
        mui_obj_t *x = mui_rt_find(today, ids[i]), *y = proto_find(proto, ids[i]);
        if (!x || !y || x->cls != y->cls || x->rect.x != y->rect.x || x->rect.y != y->rect.y) {
            printf("the id %s finds different elements\n", ids[i]);
            g_diffs++;
        }
    }
    proto_unload(proto);
    mui_rt_unload(today);
    printf("format %d: %d differences\n", PROTO_FORMAT, g_diffs);
    return g_diffs != 0;
}
