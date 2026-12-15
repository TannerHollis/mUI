/* A firmware that serves a scripted page. The size check links it, so it shows
 * what the runtime and MicroPython cost on a Cortex-M0+. */
#include <mgui/mg_rt_py.h>

static char heap[24 * 1024];

static void flush(void *ctx, const mg_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mg_display_flush_done();
}

static const mg_rt_tag_t *const tags[] = { &mg_rt_tag_mgui, &mg_rt_tag_label, &mg_rt_tag_button };

static const char page[] =
    "<mgui><label id=\"t\">Hi</label><button onclick=\"f\">B</button>"
    "<script><![CDATA[\nimport mgui\ndef f(w, e):\n    mgui.find('t').text = 'x'\n]]></script></mgui>";

int main(void)
{
    int stack_top;
    mg_display_t d = { 0 };
    mg_rt_error_t err;

    d.width = 128; d.height = 64; d.band_lines = 8; d.flush = flush;
    mg_init(&d);
    mg_rt_register(tags, sizeof tags / sizeof tags[0]);
    mg_rt_py_init(heap, sizeof heap, &stack_top);
    mg_rt_load(mg_screen(), page, sizeof page - 1, &err);
    for (;;) mg_refresh();
}
