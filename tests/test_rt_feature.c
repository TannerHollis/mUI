/* SPDX-License-Identifier: Apache-2.0 */
/* A screen that needs a feature the firmware leaves out is refused with
 * `MUI_RT_E_FEATURE` and the name of the switch, not loaded with the feature
 * missing. The test builds twice: with every feature, and with all of them off. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_bundle.h>
#include <mui/mui_rt.h>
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
        if (!strcmp(name, "?")) {           /* always there: no switch may claim it */
            for (unsigned i = 0; i < ns; i++) CHECK(!(s[i].need & m));
            continue;
        }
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
        V(MUI_MAX_TABS), V(MUI_MAX_CHART_SERIES), V(MUI_MAX_GRID), V(MUI_MAX_ANIMS), V(MUI_MAX_DIRTY),
        V(MUI_MAX_FONT_RANGES), V(MUI_MAX_RLE_STOPS), V(MUI_MAX_CACHED_FONTS), V(MUI_MAX_DEPTH), V(MUI_MAX_WINDOW), V(MUI_MAX_ITEMS),
        V(MUI_MAX_BACK), V(MUI_MAX_PAGE_NAME), V(MUI_RT_MEM_SCREEN_SIZE), V(MUI_RT_MEM_IMAGE_SIZE),
        V(MUI_RT_MEM_DISPLAY_SIZE), V(MUI_RT_MEM_STORAGE_SIZE), V(MUI_RT_MEM_SCRIPT_SIZE), V(MUI_MAX_TIMERS), V(MUI_MAX_TIMER_NAME), V(MUI_MAX_CALL_DEPTH), V(MUI_MAX_VALUES),
        V(MUI_MAX_SCRIPT_TEXT), V(MUI_MAX_SCRIPT_ID), V(MUI_XML_BUF_MAX), V(MUI_XML_ATTR_MAX), V(MUI_XML_DEPTH_MAX),
    };
#undef V
    /* numbers in the headers that aren't limits: times, distances, and constants of a format */
    static const char *const skip[] = { "MUI_FADE_MS", "MUI_FLICK_MS", "MUI_BOUNCE_MS",
        "MUI_LONG_PRESS_MS", "MUI_TOUCH_SLOP", "MUI_SWIPE_MIN", "MUI_SWIPE_SPEED",
        "MUI_XML_TEXT_MAX", "MUI_FORMAT" };
    unsigned n;
    const mui_rt_target_limit_t *l = mui_rt_target_limits(&n);
    for (unsigned i = 0; i < n; i++) {
        CHECK(l[i].check <= MUI_RT_CHECK_PROJECT && l[i].name[0] && l[i].over[0]);
        /* a cost names its bytes, and only a limit of the board has one */
        CHECK(l[i].cost <= MUI_RT_COST_MEMORY && (l[i].cost == MUI_RT_COST_NONE) == (l[i].each == 0));
        const bool board = strcmp(l[i].group, "compiler") && strcmp(l[i].group, "firmware");
        CHECK(board || l[i].cost == MUI_RT_COST_NONE);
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

/* Whether one of the switches in `needs` is in the list `off` */
static bool needs_off(const char *off, const char *needs)
{
    char word[48];
    int used;
    for (; sscanf(needs, "%47s%n", word, &used) == 1; needs += used)
        if (has_word(off, word)) return true;
    return false;
}

/* Each preset names known switches, has every switch that needs one it turns
 * off, keeps what the engine needs when it has the engine, and has its sizes */
/* The memory profiles: each row sets the modes that mui_rt.h gives its profile,
 * here worked out again from the header's rules, so that one can't change alone */
static void table_mem_profiles(void)
{
    static const struct { const char *macro; int profile; } want[] = {
        { "MUI_RT_MEM_STANDARD", MUI_RT_MEM_STANDARD },
        { "MUI_RT_MEM_CONSTRAINED", MUI_RT_MEM_CONSTRAINED },
        { "MUI_RT_MEM_DYNAMIC", MUI_RT_MEM_DYNAMIC },
    };
    unsigned n;
    const mui_rt_target_mem_profile_t *p = mui_rt_target_mem_profiles(&n);
    CHECK(n == 3 && MUI_RT_MEM_PROFILE == MUI_RT_MEM_STANDARD);     /* the default is first */
    for (unsigned i = 0; i < n && i < 3; i++) {
        const int k = want[i].profile;
        CHECK(!strcmp(p[i].macro, want[i].macro) && p[i].name[0] && p[i].about[0]);
        CHECK(p[i].screen == (k != MUI_RT_MEM_CONSTRAINED) && p[i].image == (k != MUI_RT_MEM_CONSTRAINED));
        CHECK(p[i].display == (k == MUI_RT_MEM_DYNAMIC) && p[i].storage == (k == MUI_RT_MEM_DYNAMIC) &&
              p[i].script == (k == MUI_RT_MEM_DYNAMIC));
    }
    /* and this build, in the default profile, has the modes of its row */
    CHECK(p[0].screen == MUI_RT_MEM_SCREEN && p[0].image == MUI_RT_MEM_IMAGE && p[0].display == MUI_RT_MEM_DISPLAY &&
          p[0].storage == MUI_RT_MEM_STORAGE && p[0].script == MUI_RT_MEM_SCRIPT);
}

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
            if (needs_off(p[i].off, t[k].requires)) CHECK(has_word(p[i].off, t[k].macro));
        for (unsigned k = 0; k < ns; k++) {
            if (needs_off(p[i].off, s[k].requires))
                CHECK(has_word(p[i].off, s[k].macro) || (printf("%s lacks %s\n", p[i].name, s[k].macro), 0));
            if (p[i].engine && s[k].engine) CHECK(!has_word(p[i].off, s[k].macro));
        }
    }
}

/* The compiler with a profile refuses, at the element and its line, what the
 * profile's firmware would refuse: one case for each kind of rule */
static void profile_rules(void)
{
    static const struct { const char *off; const char *limit; int32_t value; const char *markup; const char *error; } cases[] = {
        /* a tag that is off, by its own switch, by the one it needs, and a tab by its tab view */
        { "MUI_USE_CHART", NULL, 0, "<mui>\n<label/>\n<chart/></mui>", "line 3: <chart>: the firmware is built with `MUI_USE_CHART=0`" },
        { "MUI_USE_LISTBOX", NULL, 0, "<mui><combobox/></mui>", "line 1: <combobox>: the firmware is built with `MUI_USE_COMBOBOX=0`" },
        { "MUI_USE_TABVIEW", NULL, 0, "<mui><tabview><tab/></tabview></mui>", "line 1: <tabview>: the firmware is built with `MUI_USE_TABVIEW=0`" },
        /* an attribute that a switch controls, also by the switch that it needs */
        { "MUI_USE_SHADOW", NULL, 0, "<mui><panel shadow=\"4\"/></mui>", "line 1: <panel>: the firmware is built with `MUI_USE_SHADOW=0`" },
        { "MUI_USE_STYLES", NULL, 0, "<mui><panel bg=\"#fff\"/></mui>", "line 1: <panel>: the firmware is built with `MUI_USE_STYLES=0`" },
        { "MUI_USE_PAGES", NULL, 0, "<mui><button goto=\"b\"/></mui>", "line 1: <button>: the firmware is built with `MUI_USE_PAGES=0`" },
        /* the attribute of a container's child, by the container's tag */
        { "MUI_USE_FLEX", NULL, 0, "<mui><panel grow=\"1\"/></mui>", "line 1: <panel>: the firmware is built with `MUI_USE_FLEX=0`" },
        /* a script */
        { "MUI_USE_SCRIPTS", NULL, 0, "<mui><label/>\n<script type=\"muis\"></script></mui>", "line 2: <script>: the firmware is built with `MUI_USE_SCRIPTS=0`" },
        /* each limit that a screen can break */
        { "", "MUI_MAX_TABS", 2, "<mui><tabview><tab/><tab/>\n<tab/></tabview></mui>", "line 2: <tabview> has 3 tabs: the firmware allows 2 (MUI_MAX_TABS)" },
        { "", "MUI_MAX_CHART_SERIES", 1, "<mui><chart values=\"1,2|3,4\"/></mui>", "line 1: <chart> has 2 series: the firmware allows 1 (MUI_MAX_CHART_SERIES)" },
        { "", "MUI_MAX_GRID", 2, "<mui><grid rows=\"1fr,1fr,1fr\"/></mui>", "line 1: <grid> has 3 tracks: the firmware allows 2 (MUI_MAX_GRID)" },
        { "", "MUI_MAX_DEPTH", 2, "<mui><panel>\n<panel/></panel></mui>", "line 2: <panel> has 3 levels: the firmware allows 2 (MUI_MAX_DEPTH)" },
        { "", "MUI_MAX_WINDOW", 40, "<mui><label text=\"0123456789012345678901234567890123456789\"/></mui>",
          "line 1: <label> has 42 bytes of strings: the firmware allows 40 (MUI_MAX_WINDOW)" },
        { "", "MUI_MAX_WINDOW", 40, "<mui><label>0123456789012345678901234567890123456789</label></mui>",
          "line 1: <label> has 41 bytes of strings: the firmware allows 40 (MUI_MAX_WINDOW)" },
        { "", "MUI_MAX_SCRIPT_ID", 8, "<mui><label id=\"abcdefghij\"/></mui>", "line 1: <label> has 11 bytes of id: the firmware allows 8 (MUI_MAX_SCRIPT_ID)" },
        /* within the limits, and what is on, compiles */
        { "MUI_USE_CHART MUI_USE_SHADOW", "MUI_MAX_TABS", 2, "<mui><tabview><tab/><tab/></tabview><panel bg=\"#fff\"/></mui>", NULL },
    };
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        mui_bundle_limit_t limit = { cases[i].limit, cases[i].value };
        const mui_bundle_profile_t profile = { cases[i].off, &limit, cases[i].limit ? 1u : 0u };
        char error[96];
        uint8_t *out = NULL;
        uint32_t size;
        CHECK(mui_bundle_set_profile(&profile, error));
        const bool ok = mui_bundle_compile_screen(cases[i].markup, strlen(cases[i].markup), &out, &size, error);
        if (cases[i].error) CHECK((!ok && !strcmp(error, cases[i].error)) || (printf("case %u: %s\n", i, error), 0));
        else CHECK(ok || (printf("case %u: %s\n", i, error), 0));
        free(out);
        /* without a profile, the compiler checks nothing, as before */
        CHECK(mui_bundle_set_profile(NULL, error));
        CHECK(mui_bundle_compile_screen(cases[i].markup, strlen(cases[i].markup), &out, &size, error));
        free(out);
    }
    /* the script bits, with the switches that need one that is off */
    {
        const mui_bundle_profile_t profile = { "MUI_USE_SCRIPTS", NULL, 0 };
        char error[96];
        CHECK(mui_bundle_set_profile(&profile, error));
        CHECK(mui_bundle_profile_without() == (MUI_RT_SCRIPT_FLOAT | MUI_RT_SCRIPT_TIMERS | MUI_RT_SCRIPT_ASSETS |
              MUI_RT_SCRIPT_STRINGS | MUI_RT_SCRIPT_TEMPLATES));
    }
    /* a name that isn't in the tables, and a limit below 1, are refused, and leave no profile */
    {
        static const mui_bundle_limit_t zero = { "MUI_MAX_TABS", 0 }, odd = { "MUI_NO_SUCH", 4 };
        const mui_bundle_profile_t bad[] = { { "MUI_USE_CHART MUI_NO_SUCH", NULL, 0 }, { "", &zero, 1 }, { "", &odd, 1 } };
        static const char *const why[] = { "not a switch of the tables: MUI_NO_SUCH", "a limit below 1: MUI_MAX_TABS",
                                           "not a limit of the tables: MUI_NO_SUCH" };
        for (unsigned i = 0; i < 3; i++) {
            char error[96];
            CHECK(!mui_bundle_set_profile(&bad[i], error) && !strcmp(error, why[i]));
            CHECK(mui_bundle_profile_without() == 0);
        }
    }
    /* every preset takes, and Full refuses nothing */
    {
        unsigned n;
        const mui_rt_target_preset_t *p = mui_rt_target_presets(&n);
        for (unsigned i = 0; i < n; i++) {
            const mui_bundle_profile_t profile = { p[i].off, NULL, 0 };
            char error[96];
            CHECK(mui_bundle_set_profile(&profile, error));
        }
        static const char full[] = "<mui theme=\"dark\"><row><panel grow=\"1\" shadow=\"2\" opacity=\"50%\" w=\"50%\" id=\"p\"/>"
            "<chart values=\"1,2|3,4|5\"/></row><tabview><tab/><tab/></tabview><button goto=\"b\"/>"
            "<script type=\"muis\"></script></mui>";
        uint8_t *out = NULL;
        uint32_t size;
        char error[96];
        CHECK(mui_bundle_compile_screen(full, sizeof full - 1, &out, &size, error) || (printf("full: %s\n", error), 0));
        free(out);
    }
    char error[96];
    mui_bundle_set_profile(NULL, error);
}

int main(void)
{
    profile_rules();
    table_needs();
    table_limits();
    table_presets();
    table_mem_profiles();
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
