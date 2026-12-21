/* SPDX-License-Identifier: Apache-2.0 */
/* A busy screen, for the test and the benchmark of line-by-line drawing. */
#include <mui/mui.h>

extern const uint8_t test_font[], test_image[], test_rle[], test_alpha[], test_pal4[], test_pal8r[], test_argb[], test_mask[];

static const mui_font_t scene_font = MUI_FONT_MEM(test_font);
static const mui_image_t scene_images[] = {
    MUI_IMAGE_MEM(test_image), MUI_IMAGE_MEM(test_rle), MUI_IMAGE_MEM(test_alpha), MUI_IMAGE_MEM(test_pal4),
    MUI_IMAGE_MEM(test_pal8r), MUI_IMAGE_MEM(test_argb), MUI_IMAGE_MEM(test_mask),
};

static mui_obj_t *scene_label;

static mui_obj_t *scene_place(mui_obj_t *o, int x, int y, int w, int h)
{
    mui_obj_set_pos(o, (int16_t)x, (int16_t)y);
    if (w) mui_obj_set_size(o, (int16_t)w, (int16_t)h);
    return o;
}

static void scene_build(int w, int h)
{
    mui_obj_t *s = mui_screen();
    mui_style()->font = &scene_font;
    scene_label = scene_place(mui_label_create(s, "Line by line, or all at once"), 4, 2, 0, 0);
    mui_obj_t *panel = scene_place(mui_panel_create(s), 6, 20, w / 2, h / 2);
    mui_obj_t *b = scene_place(mui_button_create(panel, "Button"), 8, 8, 0, 0);
    mui_obj_set_opacity(b, 150);
    scene_place(mui_checkbox_create(panel, "Check"), 8, 40, 0, 0);
    scene_place(mui_toggle_create(panel), 80, 40, 0, 0);
    scene_place(mui_slider_create(s, 0, 100), 6, h / 2 + 24, w / 3, 16);
    scene_place(mui_spinner_create(s), w - 40, 4, 32, 32);
    mui_obj_t *l = scene_place(mui_listbox_create(s), w / 2, h / 2, w / 3, h / 3);
    static const char *const items[] = { "List item one", "List item two", "List item three", "And four", "And five" };
    mui_listbox_set_items(l, items, 5);
    for (int i = 0; i < 7; i++) scene_place(mui_image_create(s, &scene_images[i]), (i * w) / 8, h - 60 + i * 3, 0, 0);
    /* the same compressed image a second time, on the same lines */
    scene_place(mui_image_create(s, &scene_images[1]), w / 3, h - 52, 0, 0);
}
