/* SPDX-License-Identifier: Apache-2.0 */
/* The firmware of the switch matrix: the same scripted screen as `arm_sc`, with
 * every tag registered that the switches leave in. Its size is the cost of a
 * full runtime on a Cortex-M0+. */
#include <string.h>

#ifndef MUI_ARM_ENGINE
#define MUI_ARM_ENGINE 1        /* 0 builds a firmware without the muis engine: the markup runtime alone */
#endif
#if MUI_ARM_ENGINE
#include <mui/mui_rt_sc.h>
#else
#include <mui/mui_rt.h>
#endif

#if MUI_ARM_ENGINE
#endif

static void flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mui_display_flush_done();
}

/* Every tag, each under the switch that builds its widget, as a generated
 * registration list looks. */
static const mui_rt_tag_t *const tags[] = {
    &mui_rt_tag_mui,
#if MUI_USE_LABEL
    &mui_rt_tag_label,
#endif
#if MUI_USE_BUTTON
    &mui_rt_tag_button,
#endif
#if MUI_USE_IMAGE
    &mui_rt_tag_image,
#endif
#if MUI_USE_PANEL
    &mui_rt_tag_panel,
#endif
#if MUI_USE_SEPARATOR
    &mui_rt_tag_separator,
#endif
#if MUI_USE_PROGRESS
    &mui_rt_tag_progress,
#endif
#if MUI_USE_SLIDER
    &mui_rt_tag_slider,
#endif
#if MUI_USE_TOGGLE
    &mui_rt_tag_toggle,
#endif
#if MUI_USE_CHECKBOX
    &mui_rt_tag_checkbox,
#endif
#if MUI_USE_RADIO
    &mui_rt_tag_radio,
#endif
#if MUI_USE_TEXTFIELD
    &mui_rt_tag_textfield,
#endif
#if MUI_USE_LISTBOX
    &mui_rt_tag_listbox,
#endif
#if MUI_USE_COMBOBOX
    &mui_rt_tag_combobox,
#endif
#if MUI_USE_SCROLLBAR
    &mui_rt_tag_scrollbar,
#endif
#if MUI_USE_TOOLTIP
    &mui_rt_tag_tooltip,
#endif
#if MUI_USE_GRID
    &mui_rt_tag_grid,
#endif
#if MUI_USE_TEXTAREA
    &mui_rt_tag_textarea,
#endif
#if MUI_USE_ARC
    &mui_rt_tag_arc,
#endif
#if MUI_USE_SPINNER
    &mui_rt_tag_spinner,
#endif
#if MUI_USE_ROLLER
    &mui_rt_tag_roller,
#endif
#if MUI_USE_CHART
    &mui_rt_tag_chart,
#endif
#if MUI_USE_DIALOG
    &mui_rt_tag_dialog,
#endif
#if MUI_USE_TABVIEW
    &mui_rt_tag_tabview,
#endif
#if MUI_USE_TABVIEW
    &mui_rt_tag_tab,
#endif
#if MUI_USE_KEYBOARD
    &mui_rt_tag_keyboard,
#endif
#if MUI_USE_SCROLLVIEW
    &mui_rt_tag_scrollview,
#endif
#if MUI_USE_FLEX
    &mui_rt_tag_row,
#endif
#if MUI_USE_FLEX
    &mui_rt_tag_column,
#endif
};

/* The bundle: one screen, compiled, and its script:
 *   <mui><label id="t">Hi</label><button onclick="f">B</button>
 *   <script type="muis">void f(button *self) { t->text = "x"; }</script></mui> */
#if MUI_ARM_ENGINE
static const uint8_t app[] __attribute__((aligned(4))) = {
    77, 85, 66, 49, 4, 5, 3, 0, 16, 189, 59, 219, 69, 1, 0, 0,
    84, 0, 0, 0, 164, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 42, 21, 216, 159, 0, 0, 0, 0, 26, 0, 0, 0,
    3, 1, 0, 0, 142, 194, 200, 210, 0, 0, 0, 0, 77, 0, 0, 0,
    2, 0, 1, 0, 8, 226, 144, 234, 28, 0, 0, 0, 133, 0, 0, 0,
    3, 1, 0, 0, 77, 85, 86, 50, 2, 67, 0, 0, 77, 0, 0, 0,
    4, 0, 2, 0, 1, 2, 0, 0, 255, 3, 1, 0, 0, 1, 4, 0,
    2, 0, 0, 255, 3, 1, 0, 0, 8, 2, 0, 116, 0, 12, 3, 0,
    72, 105, 0, 2, 0, 0, 1, 2, 0, 3, 0, 3, 1, 0, 0, 9,
    4, 0, 102, 0, 0, 0, 12, 2, 0, 66, 0, 2, 0, 0, 2, 0,
    0, 0, 0, 0, 18, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 61,
    0, 2, 0, 1, 0, 3, 0, 0, 1, 2, 74, 61, 120, 0, 0, 0,
    77, 85, 83, 67, 10, 0, 3, 0, 0, 0, 0, 0, 2, 0, 0, 0,
    1, 0, 0, 0, 24, 0, 0, 0, 133, 0, 0, 0, 33, 232, 14, 26,
    0, 0, 0, 0, 1, 0, 0, 0, 2, 0, 0, 0, 8, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 10, 0, 0, 0, 12, 0, 0, 0,
    12, 0, 0, 0, 4, 0, 1, 1, 15, 0, 0, 0, 22, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 1, 1, 0, 0, 0, 133, 0, 0, 0,
    24, 0, 0, 0, 2, 0, 0, 0, 208, 6, 94, 226, 61, 116, 0, 64,
    105, 110, 105, 116, 0, 118, 0, 102, 0, 118, 101, 0, 64, 101, 110, 116,
    101, 114, 0, 118, 0,
};
#endif

int main(void)
{
    mui_display_t d = { 0 };
#if MUI_ARM_ENGINE
    static mui_bundle_t bundle;
    mui_rt_sc_config_t config;
#endif

    d.width = 128; d.height = 64; d.band_lines = 8; d.flush = flush;
    /* Built with MUI_RT_MEM_PROFILE=MUI_RT_MEM_CONSTRAINED: every feature's block is
     * the runtime's, which the size check reports apart from the RAM. The image
     * rows, 640 bytes, hold a decoded row and a scaled row 128 pixels wide, with a
     * byte a pixel of a transparent image. */
    mui_rt_mem_setup(&d);
    mui_init(&d);
    mui_rt_register(tags, sizeof tags / sizeof tags[0]);
#if MUI_ARM_ENGINE
    const mui_asset_t file = MUI_ASSET_MEM(app);
    mui_bundle_open(&bundle, &file);
    mui_rt_set_bundle(&bundle);
    memset(&config, 0, sizeof config);
    mui_rt_sc_start(&bundle, &config);
#endif
#if MUI_USE_PAGES
    mui_rt_navigate("home");
#endif
    for (;;) {
        /* A touch panel, a wheel, and keys, so that the code that handles them is linked */
        static volatile int16_t x, y;
        static volatile bool down;
        mui_input_pointer(x, y, down);
#if MUI_USE_MULTITOUCH
        mui_input_pointer2(x, y, down);
#endif
        mui_input_wheel(x, y, 0);
        mui_input_key((uint32_t)x);
        mui_tick(1);
        mui_rt_tick(1);
        mui_refresh();
    }
}
