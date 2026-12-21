/* SPDX-License-Identifier: Apache-2.0 */
#include <mui/mui.h>
static void f(void *c, const mui_rect_t *a, const uint8_t *p, uint32_t l)
{
    (void)c; (void)a; (void)p; (void)l;
    mui_display_flush_done();
}
int main(void)
{
    mui_display_t d = { 0 };
    d.width = 8; d.height = 8; d.band_lines = 8; d.flush = f;
    if (!mui_init(&d)) return 1;
    mui_refresh();
    mui_deinit();
    return 0;
}
