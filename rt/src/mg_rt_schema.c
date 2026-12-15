#include <string.h>

#include "mgui/mg_rt_schema.h"

#define A(tag, name, type, choices)   { tag, name, MG_RT_SCHEMA_ATTR, MG_RT_SCHEMA_##type, 0, choices }
#define M(tag, name, type)            { tag, name, MG_RT_SCHEMA_MEMBER, MG_RT_SCHEMA_##type, 0, NULL }
#define MR(tag, name, type)           { tag, name, MG_RT_SCHEMA_MEMBER, MG_RT_SCHEMA_##type, MG_RT_SCHEMA_READ_ONLY, NULL }
#define MW(tag, name, type)           { tag, name, MG_RT_SCHEMA_MEMBER, MG_RT_SCHEMA_##type, MG_RT_SCHEMA_WRITE_ONLY, NULL }
#define E(tag, name)                  { tag, name, MG_RT_SCHEMA_EVENT, MG_RT_SCHEMA_TEXT, 0, NULL }

static const mg_rt_schema_row_t rows[] = {
    /* every tag */
    A("*", "id", TEXT, NULL), A("*", "x", SIZE, NULL), A("*", "y", SIZE, NULL),
    A("*", "w", SIZE, NULL), A("*", "h", SIZE, NULL), A("*", "hidden", BOOL, NULL),
    A("*", "disabled", BOOL, NULL), A("*", "opacity", NUMBER, NULL), A("*", "font", TEXT, NULL),
    A("*", "class", TEXT, NULL),
    A("*", "bg", COLOR, NULL), A("*", "color", COLOR, NULL), A("*", "radius", NUMBER, NULL),
    A("*", "border", NUMBER, NULL), A("*", "border-color", COLOR, NULL), A("*", "shadow", NUMBER, NULL),
    A("*", "goto", TEXT, NULL), A("*", "back", BOOL, NULL),
    E("*", "onclick"), E("*", "onchange"), E("*", "onsubmit"),
    M("*", "x", NUMBER), M("*", "y", NUMBER), M("*", "w", NUMBER), M("*", "h", NUMBER),
    M("*", "hidden", BOOL), M("*", "enabled", BOOL), MW("*", "opacity", NUMBER),
    /* a child of a row or a column */
    A("*", "grow", NUMBER, NULL), A("*", "margin", NUMBER, NULL),
    A("*", "self", CHOICE, "start,center,end,stretch"),
    /* a child of a grid */
    A("*", "row", NUMBER, NULL), A("*", "col", NUMBER, NULL), A("*", "row-span", NUMBER, NULL),
    A("*", "col-span", NUMBER, NULL),
    A("*", "cell", CHOICE, "fill,center,left,right,top,bottom,top-left,top-right,bottom-left,bottom-right"),

    A("label", "align", CHOICE, "left,center,right"),
    A("label", "wrap", CHOICE, "none,words,chars"),
    M("label", "text", TEXT),
    MW("button", "text", TEXT),
    A("checkbox", "text", TEXT, NULL), A("checkbox", "checked", BOOL, NULL), M("checkbox", "checked", BOOL),
    A("toggle", "on", BOOL, NULL), M("toggle", "checked", BOOL),
    A("slider", "min", NUMBER, NULL), A("slider", "max", NUMBER, NULL), A("slider", "value", NUMBER, NULL),
    M("slider", "value", NUMBER),
    A("progress", "value", NUMBER, NULL), MW("progress", "value", NUMBER),
    A("textfield", "capacity", NUMBER, NULL), A("textfield", "text", TEXT, NULL), M("textfield", "text", TEXT),
    A("image", "src", TEXT, NULL),

    A("row", "gap", NUMBER, NULL), A("row", "padding", NUMBER, NULL),
    A("row", "justify", CHOICE, "start,center,end,between,around"),
    A("row", "align", CHOICE, "start,center,end,stretch"), A("row", "wrap", BOOL, NULL),
    A("row", "autosize", BOOL, NULL),
    A("column", "gap", NUMBER, NULL), A("column", "padding", NUMBER, NULL),
    A("column", "justify", CHOICE, "start,center,end,between,around"),
    A("column", "align", CHOICE, "start,center,end,stretch"), A("column", "wrap", BOOL, NULL),
    A("column", "autosize", BOOL, NULL),
    A("grid", "rows", TEXT, NULL), A("grid", "cols", TEXT, NULL), A("grid", "gap", NUMBER, NULL),

    A("tabview", "selected", NUMBER, NULL), M("tabview", "selected", NUMBER),
    A("tab", "title", TEXT, NULL),
    A("dialog", "title", TEXT, NULL), A("dialog", "message", TEXT, NULL),
    A("dialog", "buttons", TEXT, NULL), A("dialog", "open", BOOL, NULL),
    E("dialog", "onchoice"), MR("dialog", "choice", NUMBER),
    /* the tags with no attributes of their own: mgui, panel, separator, keyboard */
};

size_t mg_rt_schema_count(void) { return sizeof rows / sizeof rows[0]; }

const mg_rt_schema_row_t *mg_rt_schema_at(size_t index)
{
    return index < sizeof rows / sizeof rows[0] ? &rows[index] : NULL;
}

int mg_rt_schema_has_tag(const char *name)
{
    static const char *const tags[] = {
        "mgui", "panel", "label", "button", "checkbox", "toggle", "slider", "progress", "separator",
        "textfield", "image", "row", "column", "grid", "tabview", "tab", "keyboard", "dialog",
    };
    for (size_t i = 0; name && i < sizeof tags / sizeof tags[0]; i++)
        if (!strcmp(tags[i], name)) return 1;
    return 0;
}
