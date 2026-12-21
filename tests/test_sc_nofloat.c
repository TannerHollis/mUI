/* SPDX-License-Identifier: Apache-2.0 */
/* A VM that is built with `MUI_USE_FLOAT=0`, and the compiler's `no_float`
 * option that goes with it. */
#include <stdio.h>
#include <string.h>

#include "mui/mui_sc.h"
#include "mui_sc_bc.h"
#include "mui/mui_rt_target.h"

static int failures;
#define CHECK(x) do { if (!(x)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #x); failures++; } } while (0)

static bool compile(const char *source, bool no_float, mui_sc_result_t *r)
{
    const mui_sc_source_t unit = { "test", source, strlen(source), 1, 0, NULL };
    mui_sc_input_t in;
    memset(&in, 0, sizeof in);
    in.units = &unit;
    in.unit_count = 1;
    in.no_float = no_float;
    return mui_sc_compile(&in, r);
}

static mui_sc_status_t load(const mui_sc_result_t *r)
{
    static mui_sc_vm_t vm;
    static uint32_t memory[1024];
    return mui_sc_init(&vm, r->image, r->size, memory, sizeof memory, NULL, 0, NULL);
}

int main(void)
{
    static const char *const needs_float[] = {
        "float level;",
        "int n = 1.5 > 1;",
        "void f(void) { char t[8]; int n = 2; format(t, \"%.1f\", n); }",
    };
    mui_sc_result_t r;

    CHECK(compile("int n = 6; void f(void) { char t[8]; format(t, \"%d\", n * 7); }", true, &r));
    CHECK(r.image && load(&r) == MUI_SC_OK);
    mui_sc_result_free(&r);

    for (size_t i = 0; i < sizeof needs_float / sizeof needs_float[0]; i++) {
        CHECK(!compile(needs_float[i], true, &r));
        CHECK(r.error_count && strstr(r.diags[0].message, "MUI_USE_FLOAT=0"));
        mui_sc_result_free(&r);
        CHECK(compile(needs_float[i], false, &r));
        CHECK(r.image && load(&r) == MUI_SC_E_FLOAT);      /* refused at load, not when it runs */
        mui_sc_result_free(&r);
    }
    /* each other feature that a firmware can leave out is an error too */
    {
        static const struct { const char *source; uint16_t without; } uses[] = {
            { "void f(void) { after(10, f); }", MUI_SC_NEEDS_TIMERS },
            { "void f(void) { every(10, f); }", MUI_SC_NEEDS_TIMERS },
            { "void f(button *b) { b->animate(\"x\", 5, 100); }", MUI_SC_NEEDS_ANIM },
            { "void f(void) { int h = asset(\"a\"); print(h); }", MUI_SC_NEEDS_ASSETS | MUI_SC_NEEDS_STRINGS },
            { "void f(void) { int a[3]; a[1] = 2; }", MUI_SC_NEEDS_ARRAYS },
            { "void f(void) { print(\"x\"); }", MUI_SC_NEEDS_STRINGS },
            { "void f(void) { char s[8]; format(s, \"%d\", 3); }", MUI_SC_NEEDS_STRINGS },
            { "void f(button *b) { b->on(\"click\", f); }", MUI_SC_NEEDS_ATTACH },
            { "void f(listbox *l) { l->items(\"a|b\"); }", MUI_SC_NEEDS_LISTS },
            { "bind b->text = \"x\";", MUI_SC_NEEDS_WATCH },
            { "void f(button *b) { b->animate(\"x\", 5, 100, \"bounce\"); }", MUI_SC_NEEDS_EASING },
        };
        static const mui_sc_element_t els[] = { { "b", "button", 1 }, { "l", "listbox", 1 } };
        for (size_t i = 0; i < sizeof uses / sizeof uses[0]; i++) {
            const mui_sc_source_t unit = { "test", uses[i].source, strlen(uses[i].source), 1, 1, NULL };
            mui_sc_input_t in;
            memset(&in, 0, sizeof in);
            in.units = &unit;
            in.unit_count = 1;
            in.elements = els;
            in.element_count = 2;
            if (!mui_sc_compile(&in, &r)) printf("case %d: %s\n", (int)i, r.diag_count ? r.diags[0].message : "?");
            CHECK(r.image && (MUI_SC_NEEDS_OF(r.image) & uses[i].without) == uses[i].without);
            mui_sc_result_free(&r);
            in.without = uses[i].without;
            if (mui_sc_compile(&in, &r)) printf("case %d: not refused\n", (int)i);
            CHECK(r.error_count && strstr(r.diags[0].message, "=0"));
            mui_sc_result_free(&r);
        }
    }
    /* the target table gives each switch its bit, and the error names the switch:
     * a tool such as Studio can say what the firmware leaves out */
    {
        static const char *const names[] = MUI_SC_NEEDS_NAMES;
        unsigned n, all = 0;
        const mui_rt_target_switch_t *s = mui_rt_target_switches(&n);
        CHECK(MUI_RT_SCRIPT_COUNT == MUI_SC_NEEDS_COUNT);
        for (unsigned i = 0; i < n; i++) {
            if (!s[i].script) continue;
            CHECK(!(s[i].script & all));                 /* one row for each bit */
            for (unsigned bit = 0; bit < MUI_SC_NEEDS_COUNT; bit++)
                if (s[i].script >> bit & 1u) CHECK(!strcmp(names[bit], s[i].macro));
            all |= s[i].script;
        }
        for (unsigned bit = 0; bit < MUI_SC_NEEDS_COUNT; bit++)     /* and a row for each switch that has one */
            CHECK((all >> bit & 1u) == (strcmp(names[bit], "?") != 0));
        char want[120];
        snprintf(want, sizeof want, MUI_RT_SCRIPT_ERROR, "MUI_USE_STRINGS");
        {
            static const char text[] = "void f(void) { print(\"x\"); }";
            const mui_sc_source_t unit = { "test", text, sizeof text - 1, 1, 0, NULL };
            mui_sc_input_t in;
            memset(&in, 0, sizeof in);
            in.units = &unit;
            in.unit_count = 1;
            in.without = MUI_RT_SCRIPT_STRINGS;
            CHECK(!mui_sc_compile(&in, &r) && r.error_count && !strcmp(r.diags[0].message, want));
            mui_sc_result_free(&r);
        }
    }
    /* an editor's two other calls say where the first `float` is */
    {
        static const char text[] = "int n;\n  float level;\n";
        const mui_sc_source_t unit = { "test", text, sizeof text - 1, 1, 0, NULL };
        mui_sc_input_t in;
        mui_sc_symbols_t symbols;
        mui_sc_c_t files;
        memset(&in, 0, sizeof in);
        in.units = &unit;
        in.unit_count = 1;
        in.no_float = true;
        CHECK(mui_sc_symbols(&in, &symbols));
        CHECK(symbols.result.error_count == 1 && symbols.result.diags[0].line == 2 && symbols.result.diags[0].column == 3);
        mui_sc_symbols_free(&symbols);
        CHECK(!mui_sc_emit_c(&in, &files));
        CHECK(files.result.error_count == 1 && files.result.diags[0].line == 2);
        mui_sc_c_free(&files);
        in.no_float = false;
        CHECK(mui_sc_emit_c(&in, &files) && strstr(files.source, "#define MUIS_FLOAT 1"));
        mui_sc_c_free(&files);
    }
    printf(failures ? "sc_nofloat: %d failures\n" : "sc_nofloat: all passed\n", failures);
    return failures != 0;
}
