#include <mgui/mgui.h>
static void f(void *c, const mg_rect_t *a, const uint8_t *p, uint32_t l)
{
    (void)c; (void)a; (void)p; (void)l;
    mg_display_flush_done();
}
int main(void)
{
    mg_display_t d = { 0 };
    d.width = 8; d.height = 8; d.band_lines = 8; d.flush = f;
    if (!mg_init(&d)) return 1;
    mg_refresh();
    mg_deinit();
    return 0;
}
