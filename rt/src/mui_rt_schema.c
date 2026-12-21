/* SPDX-License-Identifier: Apache-2.0 */
#include <string.h>

#include "mui/mui_rt_schema.h"

/* `def` is the value that the runtime uses when the attribute is absent, as text. It is "" when the value comes from
 * the style or from the content, or when there is none. `range` is the valid values, or NULL. */
#define AX(tag, name, type, choices, def, range) { tag, name, MUI_RT_SCHEMA_ATTR, MUI_RT_SCHEMA_##type, 0, choices, NULL, def, range }
#define A(tag, name, type, choices)   AX(tag, name, type, choices, "", NULL)
/* An attribute that a child has only inside the parent tags */
#define APX(name, type, choices, parent, def, range) { "*", name, MUI_RT_SCHEMA_ATTR, MUI_RT_SCHEMA_##type, 0, choices, parent, def, range }
#define AP(name, type, choices, parent) APX(name, type, choices, parent, "", NULL)
#define R(name, type)                 { "style", name, MUI_RT_SCHEMA_RULE, MUI_RT_SCHEMA_##type, 0, NULL, NULL, "", NULL }
#define M(tag, name, type)            { tag, name, MUI_RT_SCHEMA_MEMBER, MUI_RT_SCHEMA_##type, 0, NULL, NULL, "", NULL }
#define MR(tag, name, type)           { tag, name, MUI_RT_SCHEMA_MEMBER, MUI_RT_SCHEMA_##type, MUI_RT_SCHEMA_READ_ONLY, NULL, NULL, "", NULL }
#define MW(tag, name, type)           { tag, name, MUI_RT_SCHEMA_MEMBER, MUI_RT_SCHEMA_##type, MUI_RT_SCHEMA_WRITE_ONLY, NULL, NULL, "", NULL }
#define E(tag, name)                  { tag, name, MUI_RT_SCHEMA_EVENT, MUI_RT_SCHEMA_TEXT, 0, NULL, NULL, "", NULL }
/* An event that the element sends, as `click`, `change`, or `submit` */
#define S(tag, name)                  { tag, name, MUI_RT_SCHEMA_SENDS, MUI_RT_SCHEMA_TEXT, 0, NULL, NULL, "", NULL }

static const mui_rt_schema_row_t rows[] = {
    /* every tag */
    A("*", "id", TEXT, NULL), AX("*", "x", SIZE, NULL, "0", "-32768..32767"), AX("*", "y", SIZE, NULL, "0", "-32768..32767"),
    AX("*", "w", SIZE, NULL, "", "-32768..32767"), AX("*", "h", SIZE, NULL, "", "-32768..32767"), AX("*", "hidden", BOOL, NULL, "false", NULL),
    AX("*", "disabled", BOOL, NULL, "false", NULL), AX("*", "opacity", NUMBER, NULL, "255", "0..255"), A("*", "font", TEXT, NULL),
    A("*", "class", TEXT, NULL), AX("*", "touch", CHOICE, "auto,block,pass", "auto", NULL),
    AX("*", "bg", COLOR, NULL, "", "none on a panel"), A("*", "color", COLOR, NULL), AX("*", "radius", NUMBER, NULL, "", "0..255"),
    AX("*", "border", NUMBER, NULL, "", "0..255"), A("*", "border-color", COLOR, NULL), AX("*", "shadow", NUMBER, NULL, "", "0..255"),
    A("*", "goto", TEXT, NULL), AX("*", "back", BOOL, NULL, "false", NULL),
    E("*", "onclick"), E("*", "onchange"), E("*", "onsubmit"),
    M("*", "x", NUMBER), M("*", "y", NUMBER), M("*", "w", NUMBER), M("*", "h", NUMBER),
    M("*", "hidden", BOOL), M("*", "enabled", BOOL), M("*", "opacity", NUMBER),
    /* a child of a row or a column */
    APX("grow", NUMBER, NULL, "row,column", "0", "0..255"), APX("margin", NUMBER, NULL, "row,column", "0", "0..255"),
    APX("self", CHOICE, "start,center,end,stretch", "row,column", "", NULL),
    /* a child of a grid */
    APX("row", NUMBER, NULL, "grid", "0", "0..255"), APX("col", NUMBER, NULL, "grid", "0", "0..255"), APX("row-span", NUMBER, NULL, "grid", "1", "1..255"),
    APX("col-span", NUMBER, NULL, "grid", "1", "1..255"),
    APX("cell", CHOICE, "fill,center,left,right,top,bottom,top-left,top-right,bottom-left,bottom-right", "grid", "fill", NULL),

    AX("label", "align", CHOICE, "left,center,right", "left", NULL),
    AX("label", "wrap", CHOICE, "none,words,ellipsis", "none", NULL),
    M("label", "text", TEXT),
    M("button", "text", TEXT),
    A("checkbox", "text", TEXT, NULL), AX("checkbox", "checked", BOOL, NULL, "false", NULL), M("checkbox", "checked", BOOL),
    AX("toggle", "on", BOOL, NULL, "false", NULL), M("toggle", "checked", BOOL),
    AX("slider", "min", NUMBER, NULL, "0", "-32768..32767"), AX("slider", "max", NUMBER, NULL, "100", "-32768..32767"), AX("slider", "value", NUMBER, NULL, "min", "min..max"),
    M("slider", "value", NUMBER),
    AX("progress", "value", NUMBER, NULL, "0", "0..100"), M("progress", "value", NUMBER),
    AX("textfield", "capacity", NUMBER, NULL, "64", "1..4095"), A("textfield", "text", TEXT, NULL), M("textfield", "text", TEXT),
    A("image", "src", TEXT, NULL),

    AX("row", "gap", NUMBER, NULL, "0", "0..255"), AX("row", "padding", NUMBER, NULL, "0", "0..255"),
    AX("row", "justify", CHOICE, "start,center,end,between,around", "start", NULL),
    AX("row", "align", CHOICE, "start,center,end,stretch", "start", NULL), AX("row", "wrap", BOOL, NULL, "false", NULL),
    A("row", "autosize", BOOL, NULL),
    AX("column", "gap", NUMBER, NULL, "0", "0..255"), AX("column", "padding", NUMBER, NULL, "0", "0..255"),
    AX("column", "justify", CHOICE, "start,center,end,between,around", "start", NULL),
    AX("column", "align", CHOICE, "start,center,end,stretch", "start", NULL), AX("column", "wrap", BOOL, NULL, "false", NULL),
    A("column", "autosize", BOOL, NULL),
    A("grid", "rows", TEXT, NULL), A("grid", "cols", TEXT, NULL), AX("grid", "gap", NUMBER, NULL, "0", "0..255"),

    AX("tabview", "selected", NUMBER, NULL, "0", "0..255"), M("tabview", "selected", NUMBER),
    A("tab", "title", TEXT, NULL),
    A("listbox", "items", TEXT, NULL), AX("listbox", "selected", NUMBER, NULL, "-1", "-1..31"),
    M("listbox", "selected", NUMBER),
    A("combobox", "items", TEXT, NULL), AX("combobox", "selected", NUMBER, NULL, "-1", "-1..31"),
    M("combobox", "selected", NUMBER),
    A("roller", "items", TEXT, NULL), AX("roller", "selected", NUMBER, NULL, "0", "0..31"), M("roller", "selected", NUMBER),
    A("radio", "text", TEXT, NULL), AX("radio", "group", NUMBER, NULL, "0", "0..255"),
    AX("radio", "checked", BOOL, NULL, "false", NULL), M("radio", "checked", BOOL),
    AX("textarea", "capacity", NUMBER, NULL, "128", "1..4095"), A("textarea", "text", TEXT, NULL),
    AX("arc", "min", NUMBER, NULL, "0", "-32768..32767"), AX("arc", "max", NUMBER, NULL, "100", "-32768..32767"),
    AX("arc", "value", NUMBER, NULL, "min", "min..max"), AX("arc", "width", NUMBER, NULL, "", "0..255"),
    AX("arc", "readonly", BOOL, NULL, "false", NULL), M("arc", "value", NUMBER),
    AX("spinner", "period", NUMBER, NULL, "1000", "1..65535"),
    A("scrollbar", "for", TEXT, NULL), AX("scrollbar", "total", NUMBER, NULL, "100", "0..32767"),
    AX("scrollbar", "page", NUMBER, NULL, "10", "0..32767"), AX("scrollbar", "value", NUMBER, NULL, "0", "0..32767"),
    M("scrollbar", "value", NUMBER),
    A("tooltip", "for", TEXT, NULL), A("tooltip", "text", TEXT, NULL),
    AX("tooltip", "delay", NUMBER, NULL, "500", "0..65535"),
    A("chart", "values", TEXT, NULL), A("chart", "colors", TEXT, NULL), AX("chart", "type", CHOICE, "line,bar", "line", NULL),
    AX("chart", "points", NUMBER, NULL, "", "2..1024"), AX("chart", "min", NUMBER, NULL, "0", "-32768..32767"),
    AX("chart", "max", NUMBER, NULL, "100", "-32768..32767"), AX("chart", "grid", NUMBER, NULL, "0", "0..255"),
    A("mui", "theme", CHOICE, "light,dark,mono,mui-light,mui-dark"),
    A("dialog", "title", TEXT, NULL), A("dialog", "message", TEXT, NULL),
    AX("dialog", "buttons", TEXT, NULL, "OK", NULL), AX("dialog", "open", BOOL, NULL, "false", NULL),
    E("dialog", "onchoice"), MR("dialog", "choice", NUMBER),
    /* the events that an element sends: the user's tap, edit, or Enter. `goto` and `back` are a click handler, so
     * they work only on a tag that sends `click`. A closed dialog is a hidden label and sends nothing. */
    S("button", "click"), S("checkbox", "change"), S("toggle", "change"), S("slider", "change"),
    S("textfield", "change"), S("textfield", "submit"), S("tabview", "change"), S("dialog", "click"),
    S("listbox", "change"), S("listbox", "click"),
    S("combobox", "change"), S("roller", "change"), S("radio", "change"), S("textarea", "change"), S("arc", "change"),
    S("scrollbar", "change"),
    /* The element `style` holds rules, as in `.danger { bg: red }`. A selector is a
     * tag name or `.class`, and the properties are the style attributes. */
    R("bg", COLOR), R("color", COLOR), R("radius", NUMBER), R("border", NUMBER),
    R("border-color", COLOR), R("shadow", NUMBER),
    /* The element `script` holds the code of the document. */
    A("script", "type", CHOICE, "muis"),
    /* the tags with no attributes of their own: panel, separator, keyboard, scrollview */
};

size_t mui_rt_schema_count(void) { return sizeof rows / sizeof rows[0]; }

const mui_rt_schema_row_t *mui_rt_schema_at(size_t index)
{
    return index < sizeof rows / sizeof rows[0] ? &rows[index] : NULL;
}

int mui_rt_schema_has_tag(const char *name)
{
    static const char *const tags[] = {
        "mui", "panel", "label", "button", "checkbox", "toggle", "slider", "progress", "separator",
        "textfield", "image", "row", "column", "grid", "tabview", "tab", "keyboard", "dialog", "scrollview", "listbox", "combobox", "roller",
        "radio", "textarea", "arc", "spinner", "scrollbar",
        "tooltip", "chart", "style", "script",
    };
    for (size_t i = 0; name && i < sizeof tags / sizeof tags[0]; i++)
        if (!strcmp(tags[i], name)) return 1;
    return 0;
}
