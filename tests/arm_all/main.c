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
static uint32_t memory[256];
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
    &mui_rt_tag_mgui,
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
    77, 85, 66, 49, 3, 5, 3, 0, 77, 72, 165, 186, 133, 1, 0, 0,
    84, 0, 0, 0, 228, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 42, 21, 216, 159, 0, 0, 0, 0, 26, 0, 0, 0,
    3, 1, 0, 0, 142, 194, 200, 210, 0, 0, 0, 0, 144, 0, 0, 0,
    2, 0, 1, 0, 8, 226, 144, 234, 28, 0, 0, 0, 133, 0, 0, 0,
    3, 1, 0, 0, 77, 85, 86, 49, 1, 0, 0, 0, 144, 0, 0, 0,
    18, 52, 83, 213, 1, 5, 0, 0, 109, 117, 105, 0, 1, 12, 0, 1,
    108, 97, 98, 101, 108, 0, 105, 100, 0, 116, 0, 2, 2, 0, 72, 105,
    3, 0, 0, 1, 18, 0, 1, 98, 117, 116, 116, 111, 110, 0, 111, 110,
    99, 108, 105, 99, 107, 0, 102, 0, 2, 1, 0, 66, 3, 0, 0, 1,
    18, 0, 1, 115, 99, 114, 105, 112, 116, 0, 116, 121, 112, 101, 0, 109,
    117, 105, 115, 0, 2, 39, 0, 118, 111, 105, 100, 32, 102, 40, 98, 117,
    116, 116, 111, 110, 32, 42, 115, 101, 108, 102, 41, 32, 123, 32, 116, 45,
    62, 116, 101, 120, 116, 32, 61, 32, 34, 120, 34, 59, 32, 125, 3, 0,
    0, 3, 0, 0, 18, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 61,
    0, 2, 0, 1, 0, 3, 0, 0, 1, 2, 74, 61, 120, 0, 0, 0,
    77, 85, 83, 67, 8, 0, 3, 0, 0, 0, 0, 0, 2, 0, 0, 0,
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

#if !MUI_CFG_STDLIB_ALLOC
/* The library has no allocator without the standard one: a pool of the firmware's own */
static uint32_t g_pool[2048];
static size_t g_used;
static void *pool_alloc(size_t n, void *ctx)
{
    (void)ctx;
    n = (n + 3u) & ~(size_t)3u;
    if (g_used + n > sizeof g_pool) return NULL;
    void *p = (uint8_t *)g_pool + g_used;
    g_used += n;
    return p;
}
static void pool_free(void *p, void *ctx) { (void)p; (void)ctx; }
#endif

int main(void)
{
    mui_display_t d = { 0 };
#if MUI_ARM_ENGINE
    static mui_bundle_t bundle;
    mui_rt_sc_config_t config;
#endif

    d.width = 128; d.height = 64; d.band_lines = 8; d.flush = flush;
#if !MUI_CFG_STDLIB_ALLOC
    mui_set_allocator(pool_alloc, pool_free, NULL);
#endif
    mui_init(&d);
    mui_rt_register(tags, sizeof tags / sizeof tags[0]);
#if MUI_ARM_ENGINE
    const mui_asset_t file = MUI_ASSET_MEM(app);
    mui_bundle_open(&bundle, &file);
    mui_rt_set_bundle(&bundle);
    memset(&config, 0, sizeof config);
    config.memory = memory;
    config.memory_size = sizeof memory;
    mui_rt_sc_start(&bundle, &config);
#endif
#if MUI_RT_PAGES
    mui_rt_navigate("home");
#endif
    for (;;) {
        mui_rt_tick(1);
        mui_refresh();
    }
}
