/* SPDX-License-Identifier: Apache-2.0 */
/* Builds a bundle in RAM from screen files, as Studio's export or a build step
 * does on a PC: each screen and template is compiled, and the `muis` scripts in
 * their `<script>` elements become the script image. The demo and the tests use
 * it. It needs the compiler, so it never runs on a board. */
#ifndef EXAMPLE_BUNDLE_H
#define EXAMPLE_BUNDLE_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_bundle.h>
#include <mui/mui_xml.h>
#include "mui/mui_sc.h"
#include "../../rt/sc/mui_sc_xml.h"

#define EXAMPLE_FILES 16

typedef struct {
    char text[4096];            /* the text of the script */
    size_t len;
    int line;                   /* where it starts in the file */
    bool in;
    mui_xml_t *xml;
} example_script_t;

static bool example_start(void *u, const char *tag, const mui_xml_attr_t *a, uint8_t n)
{
    example_script_t *s = (example_script_t *)u;
    (void)a; (void)n;
    if (!strcmp(tag, "script")) { s->in = true; s->line = (int)s->xml->line; }
    return true;
}
static bool example_end(void *u, const char *tag)
{
    if (!strcmp(tag, "script")) ((example_script_t *)u)->in = false;
    return true;
}
static bool example_text(void *u, const char *text, uint16_t len)
{
    example_script_t *s = (example_script_t *)u;
    if (!s->in) return true;
    if (len >= sizeof s->text - s->len) return false;
    memcpy(s->text + s->len, text, len);
    s->len += len;
    return true;
}

static bool example_script(const char *text, size_t len, example_script_t *out)
{
    static const mui_xml_handler_t handler = { example_start, example_end, example_text };
    static mui_xml_t xml;
    memset(out, 0, sizeof *out);
    out->xml = &xml;
    mui_xml_init(&xml, &handler, out);
    return mui_xml_feed(&xml, text, len) && mui_xml_finish(&xml);
}

static char *example_read(const char *dir, const char *name, size_t *len)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s.screen", dir, name);
    FILE *f = fopen(path, "rb");
    if (!f) { fprintf(stderr, "can't read %s\n", path); return NULL; }
    char *text = (char *)malloc(8192);
    *len = text ? fread(text, 1, 8192, f) : 0;
    fclose(f);
    return text;
}

/* Compiles the screens `screens[0..nscreens)` and the templates, which are
 * files in `dir` named without ".screen". `names` are the names of the templates
 * in scripts. `board` declares the firmware's functions, or is NULL. Returns the
 * bundle, which you free with `free()`, or NULL after printing why. */
static uint8_t *example_bundle(const char *dir, const char *const *screens, size_t nscreens,
                               const char *const *templates, const char *const *names, size_t ntemplates,
                               const char *board, uint32_t *size)
{
    static example_script_t scripts[EXAMPLE_FILES];
    static char tags[EXAMPLE_FILES][32];
    mui_sc_source_t units[1 + EXAMPLE_FILES], board_unit;
    mui_sc_template_t list[EXAMPLE_FILES];
    mui_sc_elements_t elements, parts[EXAMPLE_FILES];
    mui_bundle_item_t items[3 * EXAMPLE_FILES + 1];
    char code_names[EXAMPLE_FILES][8], why[96];
    uint8_t *compiled[2 * EXAMPLE_FILES];
    size_t nitems = 0, ncompiled = 0;
    uint8_t *result = NULL;
    if (nscreens + ntemplates > EXAMPLE_FILES) return NULL;
    memset(units, 0, sizeof units);
    memset(&board_unit, 0, sizeof board_unit);
    memset(&elements, 0, sizeof elements);
    memset(parts, 0, sizeof parts);
    memset(items, 0, sizeof items);
    units[0].name = "global";
    units[0].text = "";
    units[0].first_line = 1;

    bool ok = true;
    for (size_t i = 0; ok && i < nscreens + ntemplates; i++) {
        const bool is_template = i >= nscreens;
        const size_t t = i - nscreens;
        const char *file = is_template ? templates[t] : screens[i];
        size_t len;
        char *text = example_read(dir, file, &len);
        uint32_t n = 0;
        ok = text && mui_bundle_compile_screen(text, len, &compiled[ncompiled], &n, why);
        if (!ok) {
            if (text) fprintf(stderr, "%s.screen: %s\n", file, why);
            free(text);
            break;
        }
        const char *name = is_template ? names[t] : file;
        mui_bundle_item_t *it = &items[nitems++];
        it->name = name;
        it->kind = is_template ? MUI_BUNDLE_TEMPLATE : MUI_BUNDLE_SCREEN;
        it->section = MUI_SECTION_SCREENS;
        it->data = compiled[ncompiled++];
        it->size = n;
        it->screen = is_template ? 0 : (int)i + 1;
        ok = example_script(text, len, &scripts[i]);
        if (ok && is_template) {
            ok = mui_sc_template_from_xml(text, len, tags[t], &parts[t]);
            list[t].name = name;
            list[t].tag = tags[t];
            list[t].parts = parts[t].list;
            list[t].part_count = parts[t].count;
        } else if (ok) {
            ok = mui_sc_elements_from_xml(text, len, (int)i + 1, &elements);
        }
        mui_sc_source_t *u = &units[1 + i];
        u->name = file;
        u->text = scripts[i].text;
        u->len = scripts[i].len;
        u->first_line = scripts[i].line ? scripts[i].line : 1;
        u->screen = is_template ? 0 : (int)i + 1;
        u->screen_name = is_template ? NULL : name;
        u->template_name = is_template ? name : NULL;
        free(text);
    }

    mui_sc_input_t in;
    mui_sc_result_t r;
    memset(&in, 0, sizeof in);
    memset(&r, 0, sizeof r);
    in.units = units;
    in.unit_count = 1 + nscreens + ntemplates;
    in.elements = elements.list;
    in.element_count = elements.count;
    in.templates = list;
    in.template_count = ntemplates;
    if (board) {
        board_unit.name = "board";
        board_unit.text = board;
        board_unit.len = strlen(board);
        board_unit.first_line = 1;
        in.board = &board_unit;
    }
    if (ok && !mui_sc_compile(&in, &r)) {
        for (size_t i = 0; i < r.diag_count; i++) {
            const int u = r.diags[i].unit;
            fprintf(stderr, "%s:%d:%d: %s\n", u < 0 ? "board" : units[u].name, r.diags[i].line, r.diags[i].column,
                    r.diags[i].message);
        }
        ok = false;
    }
    for (size_t i = 0; ok && i <= nscreens; i++) {      /* "main", and "@<number>" for each screen */
        const uint8_t *part = NULL;
        uint32_t len = 0;
        if (!mui_sc_part(r.image, r.size, (unsigned)i, &part, &len)) continue;
        mui_bundle_item_t *it = &items[nitems++];
        if (i) snprintf(code_names[i - 1], sizeof code_names[0], "@%u", (unsigned)i);
        it->name = i ? code_names[i - 1] : "main";
        it->kind = MUI_BUNDLE_SCRIPT;
        it->section = MUI_SECTION_SCRIPTS;
        it->data = part;
        it->size = len;
    }
    mui_bundle_image_t img;
    memset(&img, 0, sizeof img);
    if (ok && mui_bundle_write(items, nitems, NULL, &img)) {
        result = (uint8_t *)malloc(img.file_size);
        if (result) {
            memcpy(result, img.file, img.file_size);
            *size = img.file_size;
        }
        mui_bundle_free(&img);
    }
    mui_sc_result_free(&r);
    mui_sc_elements_free(&elements);
    for (size_t t = 0; t < ntemplates; t++) mui_sc_elements_free(&parts[t]);
    for (size_t i = 0; i < ncompiled; i++) free(compiled[i]);
    return result;
}

#endif
