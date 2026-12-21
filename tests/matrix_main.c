/* SPDX-License-Identifier: Apache-2.0 */
#include <mui/mui.h>
static void f(void *c, const mui_rect_t *a, const uint8_t *p, uint32_t l)
{
    (void)c; (void)a; (void)p; (void)l;
    mui_display_flush_done();
}
int main(void)
{
    static uint32_t screen[64], bands[16];
    const mui_config_t c = {
        .width = 8, .height = 8, .flush = f, .memory.screen = MUI_MEM(screen), .memory.bands = MUI_MEM(bands),
    };
    if (!mui_begin(&c)) return 1;
    mui_refresh();
    mui_deinit();
    return 0;
}
