/* Compiles a screen into records, for `mui_rt_load_screen()`. It runs
 * on the host. It uses the parser and the limits of the runtime, so a screen
 * that compiles is one that the board can read, if both have the same
 * `MUI_XML_*` settings. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mui/mui_bundle.h"
#include "mui/mui_rt_target.h"

typedef struct {
    uint8_t *data;
    size_t size, cap;
    char *text;                 /* the text since the last tag */
    size_t text_len, text_cap;
    const char *why;
    uint32_t needs;             /* `MUI_RT_NEED_*` of what the screen uses */
} writer_t;

static bool append(writer_t *w, const void *data, size_t len)
{
    if (w->size + len > w->cap) {
        size_t cap = w->cap ? w->cap : 256;
        while (cap < w->size + len) cap *= 2;
        uint8_t *grown = (uint8_t *)realloc(w->data, cap);
        if (!grown) { w->why = "out of memory"; return false; }
        w->data = grown;
        w->cap = cap;
    }
    if (len) memcpy(w->data + w->size, data, len);
    w->size += len;
    return true;
}

static bool record(writer_t *w, uint8_t kind, const void *data, size_t len)
{
    uint8_t r[3] = { kind, (uint8_t)len, (uint8_t)(len >> 8) };
    return append(w, r, sizeof r) && append(w, data, len);
}

/* Writes the text before a tag. White space alone says nothing to the runtime. */
static bool flush_text(writer_t *w)
{
    size_t i = 0, len = w->text_len;
    w->text_len = 0;
    while (i < len && strchr(" \t\r\n", w->text[i])) i++;
    if (i == len) return true;
    for (size_t at = 0; at < len; at += MUI_XML_TEXT_MAX) {
        size_t n = len - at < MUI_XML_TEXT_MAX ? len - at : MUI_XML_TEXT_MAX;
        if (!record(w, 2, w->text + at, n)) return false;
    }
    return true;
}

/* Notes what the screen uses, for the header */
static void note_needs(writer_t *w, const char *name, const mui_xml_attr_t *attrs, uint8_t count)
{
    static const struct { const char *name; uint32_t need; } by_name[] = {
        { "id", MUI_RT_NEED_IDS }, { "onclick", MUI_RT_NEED_HANDLERS }, { "onchange", MUI_RT_NEED_HANDLERS },
        { "onsubmit", MUI_RT_NEED_HANDLERS }, { "onchoice", MUI_RT_NEED_HANDLERS },
        { "bg", MUI_RT_NEED_STYLE }, { "color", MUI_RT_NEED_STYLE }, { "radius", MUI_RT_NEED_STYLE },
        { "border", MUI_RT_NEED_BORDER | MUI_RT_NEED_STYLE }, { "border-color", MUI_RT_NEED_BORDER | MUI_RT_NEED_STYLE },
        { "shadow", MUI_RT_NEED_SHADOW | MUI_RT_NEED_STYLE },
        { "class", MUI_RT_NEED_CLASSES }, { "theme", MUI_RT_NEED_THEME }, { "opacity", MUI_RT_NEED_OPACITY },
        { "touch", MUI_RT_NEED_TOUCH }, { "goto", MUI_RT_NEED_PAGES | MUI_RT_NEED_HANDLERS },
        { "back", MUI_RT_NEED_PAGES | MUI_RT_NEED_HANDLERS },
        { "grow", MUI_RT_NEED_FLEX_ITEM }, { "margin", MUI_RT_NEED_FLEX_ITEM }, { "self", MUI_RT_NEED_FLEX_ITEM },
        { "row", MUI_RT_NEED_GRID_ITEM }, { "col", MUI_RT_NEED_GRID_ITEM }, { "row-span", MUI_RT_NEED_GRID_ITEM },
        { "col-span", MUI_RT_NEED_GRID_ITEM }, { "cell", MUI_RT_NEED_GRID_ITEM },
    };
    if (!strcmp(name, "script")) w->needs |= MUI_RT_NEED_SCRIPTS;
    if (!strcmp(name, "style")) w->needs |= MUI_RT_NEED_CLASSES;
    for (uint8_t i = 0; i < count; i++) {
        const char *a = attrs[i].name, *v = attrs[i].value;
        for (size_t k = 0; k < sizeof by_name / sizeof by_name[0]; k++)
            if (!strcmp(a, by_name[k].name)) w->needs |= by_name[k].need;
        if (!strcmp(a, "bg") && !strcmp(v, "none")) w->needs |= MUI_RT_NEED_PANEL_NONE;
        if ((!strcmp(a, "x") || !strcmp(a, "y") || !strcmp(a, "w") || !strcmp(a, "h")) && strchr(v, '%'))
            w->needs |= MUI_RT_NEED_PERCENT;
    }
}

static bool on_start(void *user, const char *name, const mui_xml_attr_t *attrs, uint8_t count)
{
    writer_t *w = (writer_t *)user;
    char data[MUI_XML_BUF_MAX + 1];
    size_t n = 0;
    if (!strcmp(name, "script")) {      /* `muis` is the only script language */
        const char *type = NULL;
        for (uint8_t i = 0; i < count; i++)
            if (!strcmp(attrs[i].name, "type")) type = attrs[i].value;
        if (!type || !*type || !strcmp(type, "tinyscript")) {
            w->why = "<script> needs type=\"muis\": TinyScript was removed";
            return false;
        }
    }
    note_needs(w, name, attrs, count);
    data[n++] = (char)count;
    for (int i = -1; i < 2 * count; i++) {
        const char *s = i < 0 ? name : i & 1 ? attrs[i / 2].value : attrs[i / 2].name;
        size_t len = strlen(s) + 1;
        if (len > sizeof data - n) { w->why = "an element is too big"; return false; }
        memcpy(data + n, s, len);
        n += len;
    }
    return flush_text(w) && record(w, 1, data, n);
}

static bool on_end(void *user, const char *name)
{
    writer_t *w = (writer_t *)user;
    (void)name;
    return flush_text(w) && record(w, 3, NULL, 0);
}

static bool on_text(void *user, const char *text, uint16_t len)
{
    writer_t *w = (writer_t *)user;
    if (w->text_len + len > w->text_cap) {
        size_t cap = (w->text_len + len) * 2;
        char *grown = (char *)realloc(w->text, cap);
        if (!grown) { w->why = "out of memory"; return false; }
        w->text = grown;
        w->text_cap = cap;
    }
    memcpy(w->text + w->text_len, text, len);
    w->text_len += len;
    return true;
}

bool mui_bundle_compile_screen(const char *text, size_t len, uint8_t **out, uint32_t *size, char error[96])
{
    static const mui_xml_handler_t handler = { on_start, on_end, on_text };
    writer_t w = { 0 };
    uint8_t header[16] = { 'M', 'U', 'V', '1', 1 };
    mui_xml_t x;
    *out = NULL;
    *size = 0;
    error[0] = 0;
    mui_xml_init(&x, &handler, &w);
    bool ok = append(&w, header, sizeof header);
    if (ok) ok = mui_xml_feed(&x, text, len) && mui_xml_finish(&x);
    free(w.text);
    if (ok && w.size > 0x7FFFFFFFu) { w.why = "the screen is too large"; ok = false; }
    if (!ok) {
        if (w.why) snprintf(error, 96, "%s", w.why);
        else snprintf(error, 96, "line %u: %s", (unsigned)x.line, mui_xml_error_text(x.error));
        free(w.data);
        return false;
    }
    uint32_t crc = 0xFFFFFFFFu, total = (uint32_t)w.size;
    for (size_t i = sizeof header; i < w.size; i++) {
        crc ^= w.data[i];
        for (int bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    crc = ~crc;
    for (int i = 0; i < 3; i++) w.data[5 + i] = (uint8_t)(w.needs >> (8 * i));
    for (int i = 0; i < 4; i++) {
        w.data[8 + i] = (uint8_t)(total >> (8 * i));
        w.data[12 + i] = (uint8_t)(crc >> (8 * i));
    }
    *out = w.data;
    *size = total;
    return true;
}
