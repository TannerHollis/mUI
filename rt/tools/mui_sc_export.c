/* SPDX-License-Identifier: Apache-2.0 */
/* `mui_sc_export [--no-float] outdir board.muis global.muis [screen.muis name.screen]... [Name=file.screen[,script.muis]]...` writes
 * `muis_scripts.h` and `muis_scripts.c`. The screens are numbered from 1. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mui/mui_sc.h"
#include "mui_sc_xml.h"

#define SCREENS 64

static char *read_file(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    char *text = (char *)malloc(1u << 16);
    *len = f && text ? fread(text, 1, 1u << 16, f) : 0;
    bool ok = f && text && !ferror(f) && *len < (1u << 16);
    if (f) fclose(f);
    if (!ok) {
        fprintf(stderr, "%s: can't read it, or it is 64 KB or more\n", path);
        exit(1);
    }
    return text;
}

static bool write_text(const char *dir, const char *name, const char *text)
{
    char path[1024];
    if (snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path) return false;
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    bool ok = fwrite(text, 1, strlen(text), f) == strlen(text);
    return !fclose(f) && ok;
}

int main(int argc, char **argv)
{
    /* `--no-float`, first: the firmware has no `float` */
    const bool no_float = argc > 1 && !strcmp(argv[1], "--no-float");
    if (no_float) argv++, argc--;
    /* the templates come last: `Name=file.screen`, with `,script.muis` for one that has a script */
    int templates = 0;
    while (argc - templates > 4 && strchr(argv[argc - templates - 1], '=')) templates++;
    if (argc - templates < 4 || (argc - templates - 4) % 2 || (argc - templates - 4) / 2 > SCREENS || templates > SCREENS) {
        fprintf(stderr, "usage: mui_sc_export [--no-float] outdir board.muis global.muis [screen.muis name.screen]... "
                        "[Name=file.screen[,script.muis]]...\n");
        return 2;
    }
    static mui_sc_source_t units[1 + 2 * SCREENS];
    static const char *paths[1 + 2 * SCREENS];
    static mui_sc_template_t list[SCREENS];
    static mui_sc_elements_t parts[SCREENS];
    static char tags[SCREENS][32];
    mui_sc_elements_t elements;
    memset(&elements, 0, sizeof elements);
    mui_sc_source_t board = { "board", NULL, 0, 1, 0, NULL };
    board.text = read_file(argv[2], &board.len);

    int n = 1 + (argc - templates - 4) / 2;
    for (int i = 0; i < n; i++) {
        paths[i] = i ? argv[4 + 2 * (i - 1)] : argv[3];
        units[i].name = units[i].screen_name = paths[i];
        units[i].text = read_file(paths[i], &units[i].len);
        units[i].first_line = 1;
        units[i].screen = i;
        if (!i) continue;
        size_t len;
        const char *screen_path = argv[5 + 2 * (i - 1)];
        char *text = read_file(screen_path, &len);
        if (!mui_sc_elements_from_xml(text, len, i, &elements)) {
            fprintf(stderr, "%s:%d: %s\n", screen_path, elements.line, elements.error);
            return 1;
        }
        free(text);
    }

    int count = n;
    for (int t = 0; t < templates; t++) {
        char *name = argv[argc - templates + t], *file = strchr(name, '='), *script;
        *file++ = 0;
        script = strchr(file, ',');
        if (script) *script++ = 0;
        size_t len;
        char *text = read_file(file, &len);
        if (!mui_sc_template_from_xml(text, len, tags[t], &parts[t])) {
            fprintf(stderr, "%s:%d: %s\n", file, parts[t].line, parts[t].error);
            return 1;
        }
        free(text);
        list[t].name = name;
        list[t].tag = tags[t];
        list[t].parts = parts[t].list;
        list[t].part_count = parts[t].count;
        if (!script) continue;
        paths[count] = script;
        units[count].name = units[count].template_name = name;
        units[count].text = read_file(script, &units[count].len);
        units[count].first_line = 1;
        count++;
    }

    mui_sc_input_t in;
    memset(&in, 0, sizeof in);
    in.no_float = no_float;
    in.units = units;
    in.unit_count = (size_t)count;
    in.templates = list;
    in.template_count = (size_t)templates;
    in.board = &board;
    in.elements = elements.list;
    in.element_count = elements.count;
    mui_sc_c_t files;
    int status = 0;
    if (!mui_sc_emit_c(&in, &files)) {
        for (size_t i = 0; i < files.result.diag_count; i++) {
            const mui_sc_diag_t *d = &files.result.diags[i];
            fprintf(stderr, "%s:%d:%d: %s\n", d->unit < 0 ? argv[2] : paths[d->unit], d->line, d->column, d->message);
        }
        status = 1;
    } else if (!write_text(argv[1], "muis_scripts.h", files.header) || !write_text(argv[1], "muis_scripts.c", files.source)) {
        fprintf(stderr, "%s: can't write\n", argv[1]);
        status = 1;
    }
    mui_sc_c_free(&files);
    mui_sc_elements_free(&elements);
    for (int i = 0; i < count; i++) free((char *)units[i].text);
    for (int t = 0; t < templates; t++) mui_sc_elements_free(&parts[t]);
    free((char *)board.text);
    return status;
}
