/* SPDX-License-Identifier: Apache-2.0 */
/* The thermostat screen of the guide, on the core alone. It runs on a PC. The
 * display driver keeps the areas that it receives and throws the pixels away.
 * On a device, replace `flush` with your driver. */
#include <mui/mui.h>

#include <stdio.h>

extern const uint8_t guide_font[];          /* made by mui_bake */
static const mui_font_t font = MUI_FONT_MEM(guide_font);

static mui_obj_t *reading;                  /* the label that shows the set point */
static uint32_t screen_ram[512];             /* 2 KB for the widgets */
static uint32_t band_ram[MUI_BAND_BYTES(240, 15) / 4];
static int bands;                           /* how many bands reached the "display" */

/* Runs in the main context, when the user moves the slider. */
static void on_slider(mui_obj_t *slider, mui_event_t event, void *user)
{
    (void)user;
    if (event != MUI_EV_CHANGED) return;
    char text[8];
    snprintf(text, sizeof text, "%d", mui_slider_value(slider));
    mui_label_set_text(reading, text);      /* marks the label's area as changed */
}

static void flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)pixels;
    bands++;
    printf("band %d: x %d, y %d, %d x %d pixels, %u bytes\n", bands, area->x, area->y, area->w, area->h, (unsigned)len);
    mui_display_flush_done();               /* a real driver calls this from the DMA interrupt */
}

int main(void)
{
    const mui_config_t config = {
        .width = 240, .height = 135, .flush = flush, .font = &font,
        .memory.screen = MUI_MEM(screen_ram),
        .memory.bands = MUI_MEM(band_ram),
    };
    if (!mui_begin(&config)) return 1;

    mui_obj_t *title = mui_label_create(mui_screen(), "Temperature");
    mui_obj_set_pos(title, 12, 10);

    mui_obj_t *slider = mui_slider_create(mui_screen(), 15, 30);
    mui_obj_set_pos(slider, 12, 50);
    mui_obj_set_size(slider, 160, 20);
    mui_obj_set_callback(slider, on_slider, NULL);

    reading = mui_label_create(mui_screen(), "15");
    mui_obj_set_pos(reading, 190, 50);

    mui_refresh();                          /* the first frame draws the whole screen */
    int first = bands;

    /* A tap on the slider. The library finds the slider, moves it, and calls
     * on_slider(). */
    puts("tap");
    mui_input_pointer(92, 60, true);
    mui_input_pointer(92, 60, false);
    mui_refresh();                          /* draws only what changed */

    int value = mui_slider_value(slider), second = bands - first;
    printf("set point %d, label \"%s\"\n", value, mui_label_text(reading));
    mui_deinit();
    return first == 9 && second == 2 && value == 23 ? 0 : 1;
}
