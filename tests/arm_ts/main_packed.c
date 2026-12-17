/* The same firmware as main.c, but it loads the page with
 * `mui_rt_load_packed()`. The difference in size is the cost of the loader. */
#include <mui/mui_rt_ts.h>

static char memory[2 * 1024];

static void flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mui_display_flush_done();
}

static const mui_rt_tag_t *const tags[] = { &mui_rt_tag_mui, &mui_rt_tag_label, &mui_rt_tag_button };

static const char page[] =
    "<mui><label id=\"t\">Hi</label><button onclick=\"f\">B</button>"
    "<script type=\"tinyscript\">func f(w, e) { set(t, \"text\", \"x\") }</script></mui>";

static const mui_asset_t packed = MUI_ASSET_MEM(page);

int main(void)
{
    mui_display_t d = { 0 };
    mui_rt_error_t err;

    d.width = 128; d.height = 64; d.band_lines = 8; d.flush = flush;
    mui_init(&d);
    mui_rt_register(tags, sizeof tags / sizeof tags[0]);
    mui_rt_ts_init(memory, sizeof memory);
    mui_rt_load_packed(mui_screen(), &packed, sizeof page - 1, &err);
    for (;;) mui_refresh();
}
