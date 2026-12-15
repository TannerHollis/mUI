#include "../mg_internal.h"

#if MG_USE_TABVIEW

typedef struct {
    mg_obj_t o;
    char *name[MG_CFG_TABS_MAX];
    mg_obj_t *page[MG_CFG_TABS_MAX];
    uint8_t count, selected;
} tabs_t;

static int bar_height(void) { return mg_row_height() + 2; }

static void layout(mg_obj_t *o)
{
    tabs_t *t = (tabs_t *)o;
    int bar = bar_height();
    for (int i = 0; i < t->count; i++) {
        if (!t->page[i]) continue;
        mg_obj_set_pos(t->page[i], 0, (int16_t)bar);
        mg_obj_set_size(t->page[i], o->rect.w, (int16_t)(o->rect.h - bar));
        mg_obj_set_hidden(t->page[i], i != t->selected);
    }
}

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    tabs_t *t = (tabs_t *)o;
    const mg_style_t *s = mg_obj_style(o);
    int bar = bar_height();
    for (int i = 0; i < t->count; i++) {
        int x0 = r.x + r.w * i / t->count, x1 = r.x + r.w * (i + 1) / t->count;
        mg_rect_t tab = mg_rect(x0, r.y, x1 - x0, bar);
        bool on = i == t->selected;
        mg_draw_fill(c, tab, on ? mg_widget_color(o, s->accent) : s->surface);
        mg_draw_frame(c, tab, s->control);
        mg_draw_text_in(c, tab, NULL, t->name[i], on ? s->surface : s->text, MG_TEXT_CENTER);
    }
    mg_draw_frame(c, mg_rect(r.x, r.y + bar - 1, r.w, r.h - bar + 1), s->control);
}

static void select(mg_obj_t *o, int index, bool notify)
{
    tabs_t *t = (tabs_t *)o;
    if (!t->count) return;
    uint8_t i = (uint8_t)mg_clamp16(index, 0, t->count - 1);
    if (i == t->selected) return;
    t->selected = i;
    mg_request_layout();
    mg_obj_invalidate(o);
    if (notify) mg_emit(o, MG_EV_CHANGED);
}

static bool input(mg_obj_t *o, const mg_input_t *in)
{
    tabs_t *t = (tabs_t *)o;
    if (in->type == MG_IN_PRESS || in->type == MG_IN_DRAG) return true;
    if (in->type == MG_IN_RELEASE) {
        mg_rect_t r = mg_obj_screen_rect(o);
        if (in->inside && t->count && in->y < r.y + bar_height()) select(o, (in->x - r.x) * t->count / r.w, true);
        return true;
    }
    if (in->type == MG_IN_KEY) {
        if (in->key == MG_KEY_LEFT) { select(o, t->selected - 1, true); return true; }
        if (in->key == MG_KEY_RIGHT) { select(o, t->selected + 1, true); return true; }
    }
    return false;
}

static void forget(mg_obj_t *o, const mg_obj_t *dead)
{
    tabs_t *t = (tabs_t *)o;
    for (int i = 0; i < t->count; i++)
        if (t->page[i] == dead) t->page[i] = NULL;
}

static void destroy(mg_obj_t *o)
{
    tabs_t *t = (tabs_t *)o;
    for (int i = 0; i < t->count; i++) mg_free(t->name[i]);
}
static const mg_class_t cls = { .draw = draw, .input = input, .layout = layout, .destroy = destroy,
                                .forget = forget, .focus = MG_FOCUS_ADJUST };

bool mg_is_tabview(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

mg_obj_t *mg_tabview_create(mg_obj_t *parent)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(tabs_t));
    if (!o) return NULL;
    mg_obj_set_size(o, 160, 100);
    return o;
}

mg_obj_t *mg_tabview_add(mg_obj_t *o, const char *name)
{
    tabs_t *t = (tabs_t *)o;
    if (!mg_is_tabview(o) || t->count >= MG_CFG_TABS_MAX) return NULL;
    char *copy = mg_strdup(name ? name : "");
    mg_obj_t *page = copy ? mg_panel_create(o) : NULL;
    if (!page) { mg_free(copy); return NULL; }
    t->name[t->count] = copy;
    t->page[t->count] = page;
    t->count++;
    mg_request_layout();
    mg_obj_invalidate(o);
    return page;
}

void mg_tabview_select(mg_obj_t *o, uint8_t index) { if (mg_is_tabview(o)) select(o, index, false); }
int16_t mg_tabview_selected(const mg_obj_t *o)
{
    const tabs_t *t = (const tabs_t *)o;
    return mg_is_tabview(o) && t->count ? t->selected : -1;
}

#else
typedef int mg_unused_t;
#endif
