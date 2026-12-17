/* A firmware that serves a scripted page. The size check links it, so it shows
 * what the runtime and TinyScript cost on a Cortex-M0+. */
#include <mui/mui_rt_ts.h>

static char memory[2 * 1024];

static void flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mui_display_flush_done();
}

static const mui_rt_tag_t *const tags[] = { &mui_rt_tag_mui, &mui_rt_tag_label, &mui_rt_tag_button };

/* The screen, compiled with `mui_screen`:
 *   <mui><label id="t">Hi</label><button onclick="f">B</button>
 *   <script type="tinyscript">func f(w, e) { set(t, "text", "x") }</script></mui> */
static const uint8_t page[] = {
    77, 85, 86, 49, 1, 0, 0, 0, 147, 0, 0, 0, 170, 212, 192, 130, 1, 5, 0, 0,
    109, 117, 105, 0, 1, 12, 0, 1, 108, 97, 98, 101, 108, 0, 105, 100, 0, 116, 0, 2,
    2, 0, 72, 105, 3, 0, 0, 1, 18, 0, 1, 98, 117, 116, 116, 111, 110, 0, 111, 110,
    99, 108, 105, 99, 107, 0, 102, 0, 2, 1, 0, 66, 3, 0, 0, 1, 24, 0, 1, 115,
    99, 114, 105, 112, 116, 0, 116, 121, 112, 101, 0, 116, 105, 110, 121, 115, 99, 114, 105, 112,
    116, 0, 2, 36, 0, 102, 117, 110, 99, 32, 102, 40, 119, 44, 32, 101, 41, 32, 123, 32,
    115, 101, 116, 40, 116, 44, 32, 34, 116, 101, 120, 116, 34, 44, 32, 34, 120, 34, 41, 32,
    125, 3, 0, 0, 3, 0, 0,
};
static const uint32_t page_size = 147;

int main(void)
{
    mui_display_t d = { 0 };
    mui_rt_error_t err;

    d.width = 128; d.height = 64; d.band_lines = 8; d.flush = flush;
    mui_init(&d);
    mui_rt_register(tags, sizeof tags / sizeof tags[0]);
    mui_rt_ts_init(memory, sizeof memory);
    const mui_asset_t screen = MUI_ASSET_MEM(page);
    mui_rt_load_screen(mui_screen(), &screen, sizeof page, &err);
    for (;;) mui_refresh();
}
