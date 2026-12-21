/* SPDX-License-Identifier: Apache-2.0 */
#include "../mui_internal.h"

#if MUI_USE_IMAGE

typedef struct {
    mui_obj_t o;
    const mui_image_t *img;
    mui_color_t tint;
#if MUI_USE_IMG_SCALE
    uint8_t scale;
#endif
#if MUI_USE_IMG_NINE
    mui_insets_t nine;
#endif
} image_t;

#if MUI_USE_IMG_NINE
static bool is_nine(const image_t *i) { return i->nine.left | i->nine.top | i->nine.right | i->nine.bottom; }
#endif

static void draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    image_t *i = (image_t *)o;
#if MUI_USE_IMG_NINE
    if (is_nine(i)) { mui_draw_image_nine(c, r, i->img, i->nine, i->tint); return; }
#endif
#if MUI_USE_IMG_SCALE
    if (i->scale > 1) { mui_draw_image_scaled(c, r.x, r.y, i->img, i->tint, i->scale); return; }
#endif
    mui_draw_image(c, r.x, r.y, i->img, i->tint);
}
static const mui_class_t cls = { .through = true, .draw = draw };

bool mui_is_image(const mui_obj_t *o) { return mui_obj_is(o, &cls); }

/* Sizes the object to the image, unless it is a nine-slice that you resize */
static void fit(image_t *i)
{
    int16_t w = 0, h = 0;
    mui_image_size(i->img, &w, &h);
#if MUI_USE_IMG_NINE
    if (is_nine(i)) { mui_obj_invalidate(&i->o); return; }
#endif
#if MUI_USE_IMG_SCALE
    if (i->scale > 1) { w = (int16_t)(w * i->scale); h = (int16_t)(h * i->scale); }
#endif
    mui_obj_set_size(&i->o, w, h);
    mui_obj_invalidate(&i->o);
}

void mui_image_set_source(mui_obj_t *o, const mui_image_t *img)
{
    if (!mui_is_image(o)) return;
    ((image_t *)o)->img = img;
    fit((image_t *)o);
}
mui_obj_t *mui_image_create(mui_obj_t *parent, const mui_image_t *img)
{
    mui_obj_t *o = mui_obj_new(parent, &cls, sizeof(image_t));
    if (!o) return NULL;
    ((image_t *)o)->tint = mui_style()->text;
    mui_image_set_source(o, img);
    return o;
}
void mui_image_set_tint(mui_obj_t *o, mui_color_t tint)
{
    if (!mui_is_image(o)) return;
    ((image_t *)o)->tint = tint;
    mui_obj_invalidate(o);
}
#if MUI_USE_IMG_SCALE
void mui_image_set_scale(mui_obj_t *o, uint8_t scale)
{
    if (!mui_is_image(o)) return;
    ((image_t *)o)->scale = scale;
    fit((image_t *)o);
}
#endif
#if MUI_USE_IMG_NINE
void mui_image_set_nine(mui_obj_t *o, mui_insets_t insets)
{
    if (!mui_is_image(o)) return;
    ((image_t *)o)->nine = insets;
    fit((image_t *)o);
}
#endif

#else
typedef int mui_unused_t;
#endif
