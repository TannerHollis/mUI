#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mui_sc_xml.h"
#include "mui/mui_xml.h"

typedef struct { mui_sc_elements_t *out; int screen; bool memory; } walk_t;

static bool on_start(void *user, const char *tag, const mui_xml_attr_t *attrs, uint8_t count)
{
    walk_t *w = (walk_t *)user;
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

static bool on_end(void *user, const char *tag) { (void)user; (void)tag; return true; }
static bool on_text(void *user, const char *text, uint16_t len) { (void)user; (void)text; (void)len; return true; }

bool mui_sc_elements_from_xml(const char *text, size_t len, int screen, mui_sc_elements_t *elements)
{
    static const mui_xml_handler_t handler = { on_start, on_end, on_text };
    walk_t w = { elements, screen, true };
    mui_xml_t *x = (mui_xml_t *)malloc(sizeof *x);
    if (!x) {
        snprintf(elements->error, sizeof elements->error, "out of memory");
        return false;
    }
    mui_xml_init(x, &handler, &w);
    bool ok = mui_xml_feed(x, text, len) && mui_xml_finish(x);
    if (!ok) {
        snprintf(elements->error, sizeof elements->error, "%s", w.memory ? mui_xml_error_text(x->error) : "out of memory");
        elements->line = x->line;
    }
    free(x);
    return ok;
}

void mui_sc_elements_free(mui_sc_elements_t *elements)
{
    for (size_t i = 0; i < elements->count; i++) free((void *)elements->list[i].id);
    free(elements->list);
    memset(elements, 0, sizeof *elements);
}
