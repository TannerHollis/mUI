#include "../mg_internal.h"

#if MG_USE_IMAGE

typedef struct {
    mg_obj_t o;
    const mg_image_t *img;
    mg_color_t tint;
#if MG_CFG_IMG_SCALE
    uint8_t scale;
#endif
#if MG_CFG_IMG_NINE
    mg_insets_t nine;
#endif
} image_t;

#if MG_CFG_IMG_NINE
static bool is_nine(const image_t *i) { return i->nine.left | i->nine.top | i->nine.right | i->nine.bottom; }
#endif

static void draw(mg_obj_t *o, mg_canvas_t *c, mg_rect_t r)
{
    image_t *i = (image_t *)o;
#if MG_CFG_IMG_NINE
    if (is_nine(i)) { mg_draw_image_nine(c, r, i->img, i->nine, i->tint); return; }
#endif
#if MG_CFG_IMG_SCALE
    if (i->scale > 1) { mg_draw_image_scaled(c, r.x, r.y, i->img, i->tint, i->scale); return; }
#endif
    mg_draw_image(c, r.x, r.y, i->img, i->tint);
}
static const mg_class_t cls = { .draw = draw };

bool mg_is_image(const mg_obj_t *o) { return mg_obj_is(o, &cls); }

/* Sizes the object to the image, unless it is a nine-slice that you resize */
static void fit(image_t *i)
{
    int16_t w = 0, h = 0;
    mg_image_size(i->img, &w, &h);
#if MG_CFG_IMG_NINE
    if (is_nine(i)) { mg_obj_invalidate(&i->o); return; }
#endif
#if MG_CFG_IMG_SCALE
    if (i->scale > 1) { w = (int16_t)(w * i->scale); h = (int16_t)(h * i->scale); }
#endif
    mg_obj_set_size(&i->o, w, h);
    mg_obj_invalidate(&i->o);
}

void mg_image_set_source(mg_obj_t *o, const mg_image_t *img)
{
    if (!mg_is_image(o)) return;
    ((image_t *)o)->img = img;
    fit((image_t *)o);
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
#if MG_CFG_IMG_SCALE
void mg_image_set_scale(mg_obj_t *o, uint8_t scale)
{
    if (!mg_is_image(o)) return;
    ((image_t *)o)->scale = scale;
    fit((image_t *)o);
}
#endif
#if MG_CFG_IMG_NINE
void mg_image_set_nine(mg_obj_t *o, mg_insets_t insets)
{
    if (!mg_is_image(o)) return;
    ((image_t *)o)->nine = insets;
    fit((image_t *)o);
}
#endif

#else
typedef int mg_unused_t;
#endif
