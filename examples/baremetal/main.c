/* SPDX-License-Identifier: Apache-2.0 */
/* A minimal port of mUI, with no heap. Replace the two `port_` functions with
 * your own. */
#include <mui/mui.h>

#define WIDTH 240
#define HEIGHT 240

static uint32_t screen_ram[512];                                /* 2 KB for the widgets */
static uint32_t band_ram[MUI_BAND_BYTES(WIDTH, 8) / 4];         /* 8 lines */

/* Start a DMA transfer of one band. Call mui_display_flush_done() from its
 * completion interrupt. */
static void port_flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mui_display_flush_done();
}

/* The milliseconds since the last call. Read your tick counter. */
static uint32_t port_elapsed_ms(void) { return 0; }

int main(void)
{
    const mui_config_t config = {
        .width = WIDTH, .height = HEIGHT, .flush = port_flush,
        .memory.screen = MUI_MEM(screen_ram),
        .memory.bands = MUI_MEM(band_ram),
    };
    if (!mui_begin(&config)) return 1;

    mui_label_create(mui_screen(), "Hello");
    for (;;) {
        mui_tick(port_elapsed_ms());
        mui_refresh_step();
    }
}
