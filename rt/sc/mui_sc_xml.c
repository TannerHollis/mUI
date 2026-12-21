/* SPDX-License-Identifier: Apache-2.0 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mui_sc_xml.h"
#include "mui/mui_xml.h"

typedef struct {
    mui_sc_elements_t *out;
    int screen;
    bool memory;
    char *tag;                  /* of a template's element, or NULL */
    int depth, tops;            /* the elements in the root element */
} walk_t;

static bool on_start(void *user, const char *tag, const mui_xml_attr_t *attrs, uint8_t count)
{
    walk_t *w = (walk_t *)user;
    if (w->depth++ == 1 && strcmp(tag, "script") && strcmp(tag, "style")) {
        w->tops++;
        if (w->tag) snprintf(w->tag, 32, "%s", tag);
    }
    for (uint8_t i = 0; i < count; i++) {
        if (strcmp(attrs[i].name, "id") || !attrs[i].value[0]) continue;
        mui_sc_element_t *list = (mui_sc_element_t *)realloc(w->out->list, (w->out->count + 1) * sizeof *list);
        if (!list) return w->memory = false;
        w->out->list = list;
        size_t id = strlen(attrs[i].value) + 1, name = strlen(tag) + 1;
        char *text = (char *)malloc(id + name);         /* one block: the id, then the tag */
        if (!text) return w->memory = false;
        memcpy(text, attrs[i].value, id);
        memcpy(text + id, tag, name);
        mui_sc_element_t *e = &list[w->out->count++];
        e->id = text;
        e->tag = text + id;
        e->screen = w->screen;
    }
    return true;
}

static bool on_end(void *user, const char *tag) { ((walk_t *)user)->depth--; (void)tag; return true; }
static bool on_text(void *user, const char *text, uint16_t len) { (void)user; (void)text; (void)len; return true; }

static bool walk(const char *text, size_t len, walk_t *w)
{
    static const mui_xml_handler_t handler = { on_start, on_end, on_text };
    mui_sc_elements_t *elements = w->out;
    mui_xml_t *x = (mui_xml_t *)malloc(sizeof *x);
    if (!x) {
        snprintf(elements->error, sizeof elements->error, "out of memory");
        return false;
    }
    mui_xml_init(x, &handler, w);
    bool ok = mui_xml_feed(x, text, len) && mui_xml_finish(x);
    if (!ok) {
        snprintf(elements->error, sizeof elements->error, "%s", w->memory ? mui_xml_error_text(x->error) : "out of memory");
        elements->line = x->line;
    }
    free(x);
    return ok;
}

bool mui_sc_elements_from_xml(const char *text, size_t len, int screen, mui_sc_elements_t *elements)
{
    walk_t w = { elements, screen, true, NULL, 0, 0 };
    return walk(text, len, &w);
}

bool mui_sc_template_from_xml(const char *text, size_t len, char tag[32], mui_sc_elements_t *parts)
{
    walk_t w = { parts, 0, true, tag, 0, 0 };
    tag[0] = 0;
    if (!walk(text, len, &w)) return false;
    if (w.tops == 1) return true;
    snprintf(parts->error, sizeof parts->error, "a template holds exactly one element");
    parts->line = 1;
    return false;
}

void mui_sc_elements_free(mui_sc_elements_t *elements)
{
    for (size_t i = 0; i < elements->count; i++) free((void *)elements->list[i].id);
    free(elements->list);
    memset(elements, 0, sizeof *elements);
}
