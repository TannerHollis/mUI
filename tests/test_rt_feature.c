/* A screen that needs a feature the firmware leaves out is refused with
 * `MUI_RT_E_FEATURE` and the name of the switch, not loaded with the feature
 * missing. The test builds twice: with every feature, and with all of them off. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_bundle.h>
#include <mui/mui_rt_target.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static void flush(void *ctx, const mui_rect_t *area, const uint8_t *pixels, uint32_t len)
{
    (void)ctx; (void)area; (void)pixels; (void)len;
    mui_display_flush_done();
}

static const struct { const char *markup; uint32_t need; } cases[] = {
    { "<mui><label id=\"a\">x</label></mui>", MUI_RT_NEED_IDS },
    { "<mui><button onclick=\"f\">x</button></mui>", MUI_RT_NEED_HANDLERS },
    { "<mui><panel bg=\"#102030\"/></mui>", MUI_RT_NEED_STYLE },
    { "<mui><panel border=\"2\"/></mui>", MUI_RT_NEED_BORDER | MUI_RT_NEED_STYLE },
    { "<mui><panel shadow=\"4\"/></mui>", MUI_RT_NEED_SHADOW | MUI_RT_NEED_STYLE },
    /* the compiler applies the rules: a screen needs what they set, and a class that matches no rule needs nothing */
    { "<mui><label class=\"a\">x</label></mui>", 0 },
    { "<mui><style> label { color: red } </style><label>x</label></mui>", MUI_RT_NEED_STYLE },
    { "<mui><style> .b { border: 2 } </style><label class=\"b\">x</label></mui>", MUI_RT_NEED_BORDER | MUI_RT_NEED_STYLE },
    { "<mui><panel w=\"50%\"/></mui>", MUI_RT_NEED_PERCENT },
    { "<mui><script type=\"muis\">int n;</script></mui>", MUI_RT_NEED_SCRIPTS },
    { "<mui theme=\"dark\"/>", MUI_RT_NEED_THEME },
    { "<mui><panel opacity=\"100\"/></mui>", MUI_RT_NEED_OPACITY },
    { "<mui><panel touch=\"pass\"/></mui>", MUI_RT_NEED_TOUCH },
    { "<mui><button goto=\"home\">x</button></mui>", MUI_RT_NEED_PAGES | MUI_RT_NEED_HANDLERS },
    { "<mui><panel bg=\"none\"/></mui>", MUI_RT_NEED_PANEL_NONE | MUI_RT_NEED_STYLE },
    { "<mui><row><label grow=\"1\">x</label></row></mui>", MUI_RT_NEED_FLEX_ITEM },
    { "<mui><grid><label row=\"0\" col=\"1\">x</label></grid></mui>", MUI_RT_NEED_GRID_ITEM },
};

/* Each need bit belongs to exactly one row of the target tables, the row of
 * the switch that `mui_rt_need_name()` names, so a tool can read the tables */
static void table_needs(void)
{
    unsigned nt, ns, seen = 0;
    const mui_rt_target_tag_t *t = mui_rt_target_tags(&nt);
    const mui_rt_target_switch_t *s = mui_rt_target_switches(&ns);
    for (unsigned bit = 0; bit < MUI_RT_NEED_COUNT; bit++) {
        const uint32_t m = 1u << bit;
        const char *name = mui_rt_need_name(bit);
        unsigned rows = 0;
        for (unsigned i = 0; i < ns; i++)
            if (s[i].need & m) { rows++; CHECK(!strcmp(s[i].macro, name) || (printf("bit %u: %s\n", bit, s[i].macro), 0)); }
        if (!rows)                      /* a tag's children, such as `grow` in a `row` */
            for (unsigned i = 0; i < nt; i++)
                if (t[i].need & m) { rows = 1; CHECK(!strcmp(t[i].macro, name)); }
        CHECK(rows == 1 || (printf("bit %u (%s): %u rows\n", bit, name, rows), 0));
        seen |= m;
    }
    for (unsigned i = 0; i < ns; i++) CHECK(!(s[i].need & ~seen));
}

int main(void)
{
    table_needs();
    mui_display_t d = { 0 };
    static const mui_rt_tag_t *const tags[] = {
        &mui_rt_tag_mui, &mui_rt_tag_panel, &mui_rt_tag_label, &mui_rt_tag_button,
#if MUI_USE_FLEX
        &mui_rt_tag_row,
#endif
#if MUI_USE_GRID
        &mui_rt_tag_grid,
#endif
    };
    d.width = 128; d.height = 64; d.band_lines = 8; d.flush = flush;
    mui_init(&d);
    mui_rt_register(tags, sizeof tags / sizeof tags[0]);
    const uint32_t have = mui_rt_have_mask();
    printf("this build has %06x of %06x\n", (unsigned)have, (1u << MUI_RT_NEED_COUNT) - 1u);

    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        uint8_t *bin;
        uint32_t size;
        char why[96];
        mui_rt_error_t e;
        CHECK(mui_bundle_compile_screen(cases[i].markup, strlen(cases[i].markup), &bin, &size, why));
        if (!bin) continue;
        const uint32_t needs = (uint32_t)(bin[5] | (bin[6] << 8) | (bin[7] << 16));
        if (needs != cases[i].need) printf("case %d: needs %06x, expected %06x\n", (int)i, (unsigned)needs, (unsigned)cases[i].need);
        CHECK(needs == cases[i].need);
        const mui_asset_t a = MUI_ASSET_MEM(bin);
        mui_rt_doc_t *doc = mui_rt_load_screen(mui_screen(), &a, size, &e);
        if (needs & ~have) {
            unsigned bit = 0;
            while (!((needs & ~have) >> bit & 1u)) bit++;
            CHECK(!doc && e.status == MUI_RT_E_FEATURE && !strcmp(e.tag, mui_rt_need_name(bit)));
        } else {
            CHECK(doc != NULL);                 /* a feature that the firmware has still loads */
        }
        mui_rt_unload(doc);
        free(bin);
    }
    {   /* a screen that uses nothing optional loads in every build */
        static const char plain[] = "<mui><label x=\"1\" y=\"2\">hi</label></mui>";
        uint8_t *bin;
        uint32_t size;
        char why[96];
        mui_rt_error_t e;
        CHECK(mui_bundle_compile_screen(plain, sizeof plain - 1, &bin, &size, why) && !(bin[5] | bin[6] | bin[7]));
        const mui_asset_t a = MUI_ASSET_MEM(bin);
        mui_rt_doc_t *doc = mui_rt_load_screen(mui_screen(), &a, size, &e);
        CHECK(doc != NULL);
        mui_rt_unload(doc);
        free(bin);
    }
    printf(failures ? "rt_feature: %d failures\n" : "rt_feature: all passed\n", failures);
    return failures != 0;
}
