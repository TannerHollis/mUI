/* The same firmware as main.c, but it loads the page with
 * `mg_rt_load_packed()`. The difference in size is the cost of the loader. */
#include <mgui/mg_rt_ts.h>

static char memory[2 * 1024];

static void flush(void *ctx, const mg_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mg_display_flush_done();
}

static const mg_rt_tag_t *const tags[] = { &mg_rt_tag_mgui, &mg_rt_tag_label, &mg_rt_tag_button };

static const char page[] =
    "<mgui><label id=\"t\">Hi</label><button onclick=\"f\">B</button>"
    "<script type=\"tinyscript\">func f(w, e) { set(t, \"text\", \"x\") }</script></mgui>";

static const mg_asset_t packed = MG_ASSET_MEM(page);

int main(void)
{
    mg_display_t d = { 0 };
    mg_rt_error_t err;

    d.width = 128; d.height = 64; d.band_lines = 8; d.flush = flush;
    mg_init(&d);
    mg_rt_register(tags, sizeof tags / sizeof tags[0]);
    mg_rt_ts_init(memory, sizeof memory);
    mg_rt_load_packed(mg_screen(), &packed, sizeof page - 1, &err);
    for (;;) mg_refresh();
}
