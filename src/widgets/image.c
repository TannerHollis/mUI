#include "../mg_internal.h"

#if MG_USE_IMAGE

typedef struct { mg_obj_t o; const mg_image_t *img; mg_color_t tint; } image_t;

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    image_t *i = (image_t *)o;
    mg_draw_image(c, r.x, r.y, i->img, i->tint);
}
static const mg_class_t cls = { .draw = draw };

bool mg_is_image(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

void mg_image_set_source(mg_obj_t *o, const mg_image_t *img)
{
    int16_t w = 0, h = 0;
    if (!mg_is_image(o)) return;
    ((image_t *)o)->img = img;
    mg_image_size(img, &w, &h);
    mg_obj_set_size(o, w, h);
    mg_obj_invalidate(o);
}
mg_obj_t *mg_image_create(mg_obj_t *parent, const mg_image_t *img)
{
    mg_obj_t *o = mg_obj_new(parent, &cls, sizeof(image_t));
    if (!o) return NULL;
    ((image_t *)o)->tint = mg_style()->text;
    mg_image_set_source(o, img);
    return o;
}
void mg_image_set_tint(mg_obj_t *o, mg_color_t tint)
{
    if (!mg_is_image(o)) return;
    ((image_t *)o)->tint = tint;
    mg_obj_invalidate(o);
}

#else
typedef int mg_unused_t;
#endif
