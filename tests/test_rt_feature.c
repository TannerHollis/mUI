/* A screen that needs a feature the firmware leaves out is refused with
 * `MUI_RT_E_FEATURE` and the name of the switch, not loaded with the feature
 * missing. The test builds twice: with every feature, and with all of them off. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_bundle.h>
#include <mui/mui_rt_target.h>
#include <mui/mui_xml.h>
#include "mui_sc.h"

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

/* The limits table: each default is the header's value, and each limit of a
 * header has a row, so the table can't fall behind the code */
static void table_limits(void)
{
#define V(m) { #m, m }
    static const struct { const char *macro; long value; } now[] = {
        V(MUI_CFG_TABS_MAX), V(MUI_CFG_CHART_SERIES_MAX), V(MUI_CFG_GRID_MAX), V(MUI_CFG_ANIM_MAX), V(MUI_CFG_DIRTY_MAX),
        V(MUI_CFG_FONT_RANGES_MAX), V(MUI_CFG_FONT_CACHE_FONTS), V(MUI_RT_DEPTH_MAX), V(MUI_RT_WINDOW), V(MUI_RT_ITEMS_MAX),
        V(MUI_RT_NAV_DEPTH), V(MUI_RT_PAGE_NAME), V(MUI_RT_TIMER_MAX), V(MUI_RT_TIMER_NAME), V(MUI_SC_DEPTH), V(MUI_SC_STACK),
        V(MUI_SC_TEXT), V(MUI_SC_ID), V(MUI_XML_BUF_MAX), V(MUI_XML_ATTR_MAX), V(MUI_XML_DEPTH_MAX),
    };
#undef V
    /* numbers in the headers that aren't limits: times, distances, and constants of a format */
    static const char *const skip[] = { "MUI_CFG_STATE_ANIM_MS", "MUI_CFG_KINETIC_DECAY_MS", "MUI_CFG_BOUNCE_MS",
        "MUI_CFG_LONG_PRESS_MS", "MUI_CFG_TOUCH_SLOP", "MUI_CFG_SWIPE_MIN", "MUI_CFG_SWIPE_SPEED", "MUI_CFG_SCAN_RLE",
        "MUI_XML_TEXT_MAX", "MUI_CFG_FORMAT" };
    unsigned n;
    const mui_rt_target_limit_t *l = mui_rt_target_limits(&n);
    for (unsigned i = 0; i < n; i++) {
        CHECK(l[i].check <= MUI_RT_CHECK_PROJECT && l[i].name[0] && l[i].over[0]);
        if (!l[i].macro[0]) continue;
        unsigned k = 0;
        while (k < sizeof now / sizeof now[0] && strcmp(now[k].macro, l[i].macro)) k++;
        CHECK((k < sizeof now / sizeof now[0] && now[k].value == l[i].value) || (printf("limit %s\n", l[i].macro), 0));
    }
    static const char *const headers[] = { "/include/mui/mui_config.h", "/rt/include/mui/mui_rt.h", "/rt/sc/mui_sc.h",
                                           "/rt/include/mui/mui_xml.h" };
    for (unsigned h = 0; h < sizeof headers / sizeof headers[0]; h++) {
        char path[512], line[256], guarded[64] = "";
        snprintf(path, sizeof path, "%s%s", MUI_ROOT, headers[h]);
        FILE *f = fopen(path, "r");
        CHECK(f != NULL);
        while (f && fgets(line, sizeof line, f)) {
            char name[64];
            long value;
            if (sscanf(line, "#ifndef %63s", name) == 1) { strcpy(guarded, name); continue; }
            /* a default under its own `#ifndef` that is a number other than 0 or 1 */
            if (sscanf(line, "#define %63s %ld", name, &value) == 2 && !strcmp(name, guarded) && value > 1) {
                bool found = false;
                for (unsigned i = 0; i < n; i++) found = found || !strcmp(l[i].macro, name);
                for (unsigned i = 0; i < sizeof skip / sizeof skip[0]; i++) found = found || !strcmp(skip[i], name);
                CHECK(found || (printf("no row for the limit %s\n", name), 0));
            }
            guarded[0] = 0;
        }
        if (f) fclose(f);
    }
}

/* Whether the space-separated list `off` has the word `macro` */
static bool has_word(const char *off, const char *macro)
{
    const size_t n = strlen(macro);
    for (const char *p = strstr(off, macro); p; p = strstr(p + 1, macro))
        if ((p == off || p[-1] == ' ') && (p[n] == ' ' || !p[n])) return true;
    return false;
}

/* Each preset names known switches, has every switch that needs one it turns
 * off, keeps what the engine needs when it has the engine, and has its sizes */
static void table_presets(void)
{
    unsigned np, nt, ns;
    const mui_rt_target_preset_t *p = mui_rt_target_presets(&np);
    const mui_rt_target_tag_t *t = mui_rt_target_tags(&nt);
    const mui_rt_target_switch_t *s = mui_rt_target_switches(&ns);
    CHECK(np == 3 && !strcmp(p[np - 1].name, "Full") && !p[np - 1].off[0]);
    for (unsigned i = 0; i < np; i++) {
        CHECK(p[i].flash && p[i].ram && (!i || p[i].flash > p[i - 1].flash));
        char word[48];
        for (const char *w = p[i].off; *w; ) {
            size_t n = strcspn(w, " ");
            CHECK(n < sizeof word);
            memcpy(word, w, n);
            word[n] = 0;
            bool known = false;
            for (unsigned k = 0; k < nt; k++) known = known || !strcmp(t[k].macro, word);
            for (unsigned k = 0; k < ns; k++) known = known || !strcmp(s[k].macro, word);
            CHECK(known || (printf("%s: unknown %s\n", p[i].name, word), 0));
            w += n;
            while (*w == ' ') w++;
        }
        for (unsigned k = 0; k < nt; k++)
            if (t[k].requires[0] && has_word(p[i].off, t[k].requires)) CHECK(has_word(p[i].off, t[k].macro));
        for (unsigned k = 0; k < ns; k++) {
            if (s[k].requires[0] && has_word(p[i].off, s[k].requires))
                CHECK(has_word(p[i].off, s[k].macro) || (printf("%s lacks %s\n", p[i].name, s[k].macro), 0));
            if (p[i].engine && s[k].engine) CHECK(!has_word(p[i].off, s[k].macro));
        }
    }
}

int main(void)
{
    table_needs();
    table_limits();
    table_presets();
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
