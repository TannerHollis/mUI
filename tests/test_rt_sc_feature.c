/* SPDX-License-Identifier: Apache-2.0 */
/* Scripts that use timers, animation, or bindings are refused when the firmware
 * leaves them out, with the name of the switch in the log. The test builds twice:
 * with every feature, and with those five off. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_rt_sc.h>

#include "../examples/runtime/bundle.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mui_display_flush_done();
}

static char last_log[96];
static void keep_log(const char *text) { snprintf(last_log, sizeof last_log, "%s", text); }

static const struct { const char *snippet; bool have; const char *name; } cases[] = {
    { "timers", MUI_RT_TIMERS, "MUI_RT_TIMERS" },
    { "animate-pages", MUI_CFG_ANIM, "MUI_CFG_ANIM" },
    { "slider-bind", MUI_RT_WATCH, "MUI_RT_WATCH" },
    { "arrays-loops", MUI_SC_ARRAYS, "MUI_SC_ARRAYS" },
    { "attach", MUI_SC_ATTACH && MUI_SC_STRINGS, "MUI_SC_" },     /* the first missing one is named */
    { "lists", MUI_SC_LISTS && MUI_SC_STRINGS, "MUI_SC_" },
    { "label-button", true, "" },
};

int main(void)
{
    mui_display_t d = { 0 };
    static uint32_t memory[2048];
    static mui_bundle_t bundle;
    char dir[512];
    d.width = 128; d.height = 64; d.band_lines = 8; d.flush = flush;
    mui_init(&d);
    mui_rt_set_log(keep_log);
    snprintf(dir, sizeof dir, "%s/examples/runtime/snippets", MUI_ROOT);
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        const char *screens[1] = { cases[i].snippet };
        uint32_t size = 0;
        uint8_t *file = example_bundle(dir, screens, 1, NULL, NULL, 0, NULL, &size);
        CHECK(file != NULL);
        if (!file) continue;
        const mui_asset_t asset = MUI_ASSET_MEM(file);
        mui_rt_sc_config_t config;
        memset(&config, 0, sizeof config);
        config.memory = memory;
        config.memory_size = sizeof memory;
        last_log[0] = 0;
        CHECK(mui_bundle_open(&bundle, &asset));
        const mui_sc_status_t status = mui_rt_sc_start(&bundle, &config);
        if (cases[i].have) {
            CHECK(status == MUI_SC_OK);
        } else {
            CHECK(status == MUI_SC_E_FEATURE && strstr(last_log, cases[i].name));
        }
        mui_rt_sc_stop();
        free(file);
    }
    printf(failures ? "rt_sc_feature: %d failures\n" : "rt_sc_feature: all passed\n", failures);
    return failures != 0;
}
