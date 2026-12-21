/* SPDX-License-Identifier: Apache-2.0 */
/* Writes the attribute tables of docs/RUNTIME_TAGS.md from the schema table.
 *
 *   mui_rt_schema_md           Prints the tables.
 *   mui_rt_schema_md FILE      Exits with 1 if the tables in FILE, between the
 *                              markers, differ from the schema table.
 *   mui_rt_schema_md FILE -w   Rewrites the tables in FILE.
 *
 * A test runs the second form, so the page can't fall behind the table. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mui/mui_rt_schema.h"

#define BEGIN "<!-- schema:begin -->"
#define END "<!-- schema:end -->"

static char *out;
static size_t used, cap;

static void put(const char *fmt, ...)
{
    va_list ap;
    if (used + 600 > cap) {
        cap = cap ? cap * 2 : 8192;
        out = (char *)realloc(out, cap);
        if (!out) exit(2);
    }
    va_start(ap, fmt);
    used += (size_t)vsnprintf(out + used, cap - used, fmt, ap);
    va_end(ap);
}

static const char *kind_name(int kind)
{
    static const char *const names[] = { "attribute", "member", "event", "style rule", "sends" };
    return names[kind];
}

static const char *type_name(int type)
{
    static const char *const names[] = { "number", "boolean", "text", "color", "size", "choice" };
    return names[type];
}

static void generate(void)
{
    const char *seen[64];
    size_t nseen = 0;
    used = 0;
    for (size_t i = 0; i < mui_rt_schema_count(); i++) {
        const mui_rt_schema_row_t *r = mui_rt_schema_at(i);
        size_t t;
        for (t = 0; t < nseen; t++) if (!strcmp(seen[t], r->tag)) break;
        if (t < nseen) continue;
        seen[nseen++] = r->tag;
        if (!strcmp(r->tag, "*"))
            put("### Every element\n\n");
        else
            put("### `%s`\n\n", r->tag);
        put("| Name | Kind | Type | Default | Range | Notes |\n|---|---|---|---|---|---|\n");
        for (size_t j = i; j < mui_rt_schema_count(); j++) {
            const mui_rt_schema_row_t *q = mui_rt_schema_at(j);
            char notes[200] = "";
            if (strcmp(q->tag, r->tag)) continue;
            if (q->choices) snprintf(notes + strlen(notes), sizeof notes - strlen(notes), "One of `%s`. ", q->choices);
            if (q->parent) snprintf(notes + strlen(notes), sizeof notes - strlen(notes), "Only in a child of `%s`. ", q->parent);
            if (q->kind == MUI_RT_SCHEMA_MEMBER && q->access == MUI_RT_SCHEMA_READ_ONLY) strcat(notes, "A script can only read it. ");
            if (q->kind == MUI_RT_SCHEMA_MEMBER && q->access == MUI_RT_SCHEMA_WRITE_ONLY) strcat(notes, "A script can only write it. ");
            if (notes[0]) notes[strlen(notes) - 1] = 0;
            if (q->kind == MUI_RT_SCHEMA_SENDS) {
                put("| `%s` | %s | | | | |\n", q->name, kind_name(q->kind));
                continue;
            }
            put("| `%s` | %s | %s | %s%s%s | %s%s%s | %s |\n", q->name, kind_name(q->kind), type_name(q->type),
                q->def[0] ? "`" : "", q->def, q->def[0] ? "`" : "",
                q->range ? "`" : "", q->range ? q->range : "", q->range ? "`" : "", notes);
        }
        put("\n");
    }
}

int main(int argc, char **argv)
{
    generate();
    if (argc < 2) { fwrite(out, 1, used, stdout); return 0; }
    {
        FILE *f = fopen(argv[1], "rb");
        long size;
        char *doc, *b, *e;
        if (!f) { fprintf(stderr, "cannot open %s\n", argv[1]); return 2; }
        fseek(f, 0, SEEK_END);
        size = ftell(f);
        fseek(f, 0, SEEK_SET);
        doc = (char *)malloc((size_t)size + 1);
        if (!doc || fread(doc, 1, (size_t)size, f) != (size_t)size) return 2;
        fclose(f);
        doc[size] = 0;
        {
            /* Line endings don't count: a checkout with core.autocrlf, or git
             * archive, writes the file with CRLF, and the generated text has LF. */
            char *r = doc, *w = doc;
            for (; *r; r++) if (*r != '\r') *w++ = *r;
            *w = 0;
        }
        b = strstr(doc, BEGIN);
        e = strstr(doc, END);
        if (!b || !e || e < b) { fprintf(stderr, "markers missing in %s\n", argv[1]); return 2; }
        b += strlen(BEGIN);
        if (*b == '\n') b++;
        {
            /* the generated text sits between the line after BEGIN and the START of the END line */
            size_t have = (size_t)(e - b);
            if (argc > 2 && !strcmp(argv[2], "-w")) {
                f = fopen(argv[1], "wb");
                if (!f) return 2;
                fwrite(doc, 1, (size_t)(b - doc), f);
                fwrite(out, 1, used, f);
                fputs(e, f);
                fclose(f);
                return 0;
            }
            if (have != used || memcmp(b, out, used)) {
                fprintf(stderr, "%s is out of date. Run: mui_rt_schema_md %s -w\n", argv[1], argv[1]);
                return 1;
            }
        }
    }
    return 0;
}
