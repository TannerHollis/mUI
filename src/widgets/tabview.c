/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_TABVIEW

typedef struct {
    mui_obj_t o;
    char *name[MUI_CFG_TABS_MAX];
    mui_obj_t *page[MUI_CFG_TABS_MAX];
    uint8_t count, selected;
} tabs_t;

static int bar_height(void) { return mui_row_height() + 2; }

static void layout(mui_obj_t *o)
{
    tabs_t *t = (tabs_t *)o;
    int bar = bar_height();
    for (int i = 0; i < t->count; i++) {
        if (!t->page[i]) continue;
        mui_obj_set_pos(t->page[i], 0, (int16_t)bar);
        mui_obj_set_size(t->page[i], o->rect.w, (int16_t)(o->rect.h - bar));
        mui_obj_set_hidden(t->page[i], i != t->selected);
    }
}

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    tabs_t *t = (tabs_t *)o;
    const mui_style_t *s = mui_obj_style(o);
    int bar = bar_height();
    for (int i = 0; i < t->count; i++) {
        int x0 = r.x + r.w * i / t->count, x1 = r.x + r.w * (i + 1) / t->count;
        mui_rect_t tab = mui_rect(x0, r.y, x1 - x0, bar);
        bool on = i == t->selected;
        mui_draw_fill(c, tab, on ? mui_widget_color(o, s->accent) : s->surface);
        mui_draw_frame(c, tab, s->control);
        mui_draw_text_in(c, tab, NULL, t->name[i], on ? s->surface : s->text, MUI_TEXT_CENTER);
    }
    mui_draw_frame(c, mui_rect(r.x, r.y + bar - 1, r.w, r.h - bar + 1), s->control);
}

static void select(mui_obj_t *o, int index, bool notify)
{
    tabs_t *t = (tabs_t *)o;
    if (!t->count) return;
    uint8_t i = (uint8_t)mui_clamp16(index, 0, t->count - 1);
    if (i == t->selected) return;
    t->selected = i;
    mui_request_layout();
    mui_obj_invalidate(o);
    if (notify) mui_emit(o, MUI_EV_CHANGED);
}

static bool input(mui_obj_t *o, const mui_input_t *in)
{
    tabs_t *t = (tabs_t *)o;
    if (in->type == MUI_IN_PRESS || in->type == MUI_IN_DRAG) return true;
    if (in->type == MUI_IN_RELEASE) {
        mui_rect_t r = mui_obj_screen_rect(o);
        if (in->y >= r.y + bar_height()) return false;          /* a tap on the page */
        if (in->inside && t->count) select(o, (in->x - r.x) * t->count / r.w, true);
        return true;
    }
    if (in->type == MUI_IN_KEY) {
        if (in->key == MUI_KEY_LEFT) { select(o, t->selected - 1, true); return true; }
        if (in->key == MUI_KEY_RIGHT) { select(o, t->selected + 1, true); return true; }
    }
    return false;
}

static void forget(mui_obj_t *o, const mui_obj_t *dead)
{
    tabs_t *t = (tabs_t *)o;
    for (int i = 0; i < t->count; i++)
        if (t->page[i] == dead) t->page[i] = NULL;
}

static void destroy(mui_obj_t *o)
{
    tabs_t *t = (tabs_t *)o;
    for (int i = 0; i < t->count; i++) mui_free(t->name[i]);
}
static const mui_class_t cls = { .draw = draw, .input = input, .layout = layout, .destroy = destroy,
                                 .forget = forget, .focus = MUI_FOCUS_ADJUST };

bool mui_is_tabview(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

mui_obj_t *mui_tabview_create(mui_obj_t *parent)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(tabs_t));
    if (!o) return NULL;
    mui_obj_set_size(o, 160, 100);
    return o;
}

mui_obj_t *mui_tabview_add(mui_obj_t *o, const char *name)
{
    tabs_t *t = (tabs_t *)o;
    if (!mui_is_tabview(o) || t->count >= MUI_CFG_TABS_MAX) return NULL;
    char *copy = mui_strdup(name ? name : "");
    mui_obj_t *page = copy ? mui_panel_create(o) : NULL;
    if (!page) { mui_free(copy); return NULL; }
    t->name[t->count] = copy;
    t->page[t->count] = page;
    t->count++;
    mui_request_layout();
    mui_obj_invalidate(o);
    return page;
}

void mui_tabview_select(mui_obj_t *o, uint8_t index) { if (mui_is_tabview(o)) select(o, index, false); }
int16_t mui_tabview_selected(const mui_obj_t *o)
{
    const tabs_t *t = (const tabs_t *)o;
    return mui_is_tabview(o) && t->count ? t->selected : -1;
}

#else
typedef int mui_unused_t;
#endif
