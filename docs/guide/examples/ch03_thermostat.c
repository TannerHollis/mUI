/* The thermostat screen of the guide, on the core alone. It runs on a PC. The
 * display driver keeps the areas that it receives and throws the pixels away.
 * On a device, replace `flush` with your driver. */
#include <mui/mui.h>

#include <stdio.h>

extern const uint8_t guide_font[];          /* made by mg_bake */
static const mg_font_t font = MG_FONT_MEM(guide_font);

static mg_obj_t *reading;                   /* the label that shows the set point */
static int bands;                           /* how many bands reached the "display" */

/* Runs in the main context, when the user moves the slider. */
static void on_slider(mg_obj_t *slider, mg_event_t event, void *user)
{
    (void)user;
    if (event != MG_EV_CHANGED) return;
    char text[8];
    snprintf(text, sizeof text, "%d", mg_slider_value(slider));
    mg_label_set_text(reading, text);       /* marks the label's area as changed */
}

static void flush(void *ctx, const mg_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)pixels;
    bands++;
    printf("band %d: x %d, y %d, %d x %d pixels, %u bytes\n", bands, area->x, area->y, area->w, area->h, (unsigned)len);
    mg_display_flush_done();                /* a real driver calls this from the DMA interrupt */
}

int main(void)
{
    mg_display_t display = { 0 };
    display.width = 240;
    display.height = 135;
    display.band_lines = 15;
    display.flush = flush;
    if (!mg_init(&display)) return 1;
    mg_style()->font = &font;               /* before you create widgets */

    mg_obj_t *title = mg_label_create(mg_screen(), "Temperature");
    mg_obj_set_pos(title, 12, 10);

    mg_obj_t *slider = mg_slider_create(mg_screen(), 15, 30);
    mg_obj_set_pos(slider, 12, 50);
    mg_obj_set_size(slider, 160, 20);
    mg_obj_set_callback(slider, on_slider, NULL);

    reading = mg_label_create(mg_screen(), "15");
    mg_obj_set_pos(reading, 190, 50);

    mg_refresh();                           /* the first frame draws the whole screen */
    int first = bands;

    /* A tap on the slider. The library finds the slider, moves it, and calls
     * on_slider(). */
    puts("tap");
    mg_input_pointer(92, 60, true);
    mg_input_pointer(92, 60, false);
    mg_refresh();                           /* draws only what changed */

    int value = mg_slider_value(slider), second = bands - first;
    printf("set point %d, label \"%s\"\n", value, mg_label_text(reading));
    mg_deinit();
    return first == 9 && second == 2 && value == 23 ? 0 : 1;
}
