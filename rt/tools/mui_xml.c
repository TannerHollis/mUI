/* SPDX-License-Identifier: Apache-2.0 */
#include <string.h>

#include "mui/mui_xml.h"

enum {
    S_TEXT, S_LT, S_NAME, S_ENDNAME, S_ENDWS, S_INTAG, S_ANAME, S_AEQ, S_AVAL0, S_AVAL,
    S_SLASH, S_BANG, S_COMMENT, S_CDATA, S_PI, S_DECL
};

static bool is_space(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

static uint16_t hash_name(const char *s)
{
    uint16_t h = 5381;
    while (*s) h = (uint16_t)(h * 33u + (uint8_t)*s++);
    return h ? h : 1;
}

void mui_xml_init(mui_xml_t *x, const mui_xml_handler_t *handler, void *user)
{
    memset(x, 0, sizeof *x);
    x->handler = handler;
    x->user = user;
    x->line = 1;
}

static bool fail(mui_xml_t *x, mui_xml_error_t e)
{
    if (!x->error) x->error = e;
    return false;
}

static bool flush_text(mui_xml_t *x)
{
    if (!x->tlen) return true;
    uint16_t n = x->tlen;
    x->tlen = 0;
    if (x->handler->text && !x->handler->text(x->user, x->tbuf, n)) return fail(x, MUI_XML_E_ABORTED);
    return true;
}

static bool text_byte(mui_xml_t *x, char c)
{
    if (x->tlen == MUI_XML_TEXT_MAX && !flush_text(x)) return false;
    x->tbuf[x->tlen++] = c;
    return true;
}

static bool buf_byte(mui_xml_t *x, char c)
{
    if (x->len >= MUI_XML_BUF_MAX - 1) return fail(x, MUI_XML_E_TOO_BIG);
    x->buf[x->len++] = c;
    return true;
}

/* Sends one byte of decoded content to the text or the attribute value */
static bool put(mui_xml_t *x, char c) { return x->state == S_TEXT ? text_byte(x, c) : buf_byte(x, c); }

static bool put_utf8(mui_xml_t *x, uint32_t cp)
{
    if (cp < 0x80) return put(x, (char)cp);
    if (cp < 0x800) return put(x, (char)(0xC0 | (cp >> 6))) && put(x, (char)(0x80 | (cp & 0x3F)));
    if (cp < 0x10000)
        return put(x, (char)(0xE0 | (cp >> 12))) && put(x, (char)(0x80 | ((cp >> 6) & 0x3F))) &&
               put(x, (char)(0x80 | (cp & 0x3F)));
    return put(x, (char)(0xF0 | (cp >> 18))) && put(x, (char)(0x80 | ((cp >> 12) & 0x3F))) &&
           put(x, (char)(0x80 | ((cp >> 6) & 0x3F))) && put(x, (char)(0x80 | (cp & 0x3F)));
}

static bool finish_entity(mui_xml_t *x)
{
    uint32_t cp = 0;
    x->ent[x->ent_len] = 0;
    x->in_entity = 0;
    if (x->ent[0] == '#') {
        bool hex = x->ent[1] == 'x' || x->ent[1] == 'X';
        const char *p = x->ent + (hex ? 2 : 1);
        if (!*p) return fail(x, MUI_XML_E_SYNTAX);
        for (; *p; p++) {
            uint32_t d;
            if (*p >= '0' && *p <= '9') d = (uint32_t)(*p - '0');
            else if (hex && *p >= 'a' && *p <= 'f') d = (uint32_t)(*p - 'a' + 10);
            else if (hex && *p >= 'A' && *p <= 'F') d = (uint32_t)(*p - 'A' + 10);
            else return fail(x, MUI_XML_E_SYNTAX);
            cp = cp * (hex ? 16u : 10u) + d;
            if (cp > 0x10FFFFu) return fail(x, MUI_XML_E_SYNTAX);
        }
    } else if (!strcmp(x->ent, "lt")) cp = '<';
    else if (!strcmp(x->ent, "gt")) cp = '>';
    else if (!strcmp(x->ent, "amp")) cp = '&';
    else if (!strcmp(x->ent, "quot")) cp = '"';
    else if (!strcmp(x->ent, "apos")) cp = '\'';
    else return fail(x, MUI_XML_E_SYNTAX);
    return cp ? put_utf8(x, cp) : fail(x, MUI_XML_E_SYNTAX);
}

/* Handles an '&' sequence. Returns true if `c` was part of it. */
static bool entity_byte(mui_xml_t *x, char c, bool *ok)
{
    *ok = true;
    if (!x->in_entity) {
        if (c != '&') return false;
        x->in_entity = 1;
        x->ent_len = 0;
        return true;
    }
    if (c == ';') { *ok = finish_entity(x); return true; }
    if (x->ent_len >= sizeof x->ent - 1) { *ok = fail(x, MUI_XML_E_SYNTAX); return true; }
    x->ent[x->ent_len++] = c;
    return true;
}

static bool start_tag(mui_xml_t *x, bool self_close)
{
    if (x->depth >= MUI_XML_DEPTH_MAX) return fail(x, MUI_XML_E_TOO_DEEP);
    if (!flush_text(x)) return false;
    x->stack[x->depth++] = hash_name(x->buf);
    if (x->handler->start && !x->handler->start(x->user, x->buf, x->attrs, x->nattrs))
        return fail(x, MUI_XML_E_ABORTED);
    if (self_close) {
        x->depth--;
        if (x->handler->end && !x->handler->end(x->user, x->buf)) return fail(x, MUI_XML_E_ABORTED);
    }
    x->state = S_TEXT;
    return true;
}

static bool end_tag(mui_xml_t *x)
{
    if (!flush_text(x)) return false;
    x->buf[x->len] = 0;
    if (!x->depth || x->stack[x->depth - 1] != hash_name(x->buf)) return fail(x, MUI_XML_E_MISMATCH);
    x->depth--;
    if (x->handler->end && !x->handler->end(x->user, x->buf)) return fail(x, MUI_XML_E_ABORTED);
    x->state = S_TEXT;
    return true;
}

static void begin_name(mui_xml_t *x, char c, uint8_t state)
{
    x->len = 0;
    x->nattrs = 0;
    x->buf[x->len++] = c;
    x->state = state;
}

static bool step(mui_xml_t *x, char c)
{
    bool ok;
    switch (x->state) {
    case S_TEXT:
        if (c == '<') { x->state = S_LT; return true; }
        if (entity_byte(x, c, &ok)) return ok;
        return text_byte(x, c);

    case S_LT:
        if (c == '/') { x->len = 0; x->state = S_ENDNAME; return true; }
        if (c == '!') { x->state = S_BANG; x->bang = 0; return true; }
        if (c == '?') { x->state = S_PI; x->tail[0] = 0; return true; }
        if (is_space(c) || c == '>' || c == '=') return fail(x, MUI_XML_E_SYNTAX);
        begin_name(x, c, S_NAME);
        return true;

    case S_NAME:
        if (is_space(c)) { x->buf[x->len++] = 0; x->state = S_INTAG; return true; }
        if (c == '>') { x->buf[x->len] = 0; return start_tag(x, false); }
        if (c == '/') { x->buf[x->len] = 0; x->state = S_SLASH; return true; }
        return buf_byte(x, c);

    case S_ENDNAME:
        if (c == '>') return end_tag(x);
        if (is_space(c)) { x->state = S_ENDWS; return true; }
        return buf_byte(x, c);

    case S_ENDWS:
        if (c == '>') return end_tag(x);
        return is_space(c) ? true : fail(x, MUI_XML_E_SYNTAX);

    case S_INTAG:
        if (is_space(c)) return true;
        if (c == '>') return start_tag(x, false);
        if (c == '/') { x->state = S_SLASH; return true; }
        if (c == '=' || c == '"' || c == '\'') return fail(x, MUI_XML_E_SYNTAX);
        if (x->nattrs >= MUI_XML_ATTR_MAX) return fail(x, MUI_XML_E_TOO_MANY_ATTRS);
        x->attrs[x->nattrs].name = x->buf + x->len;
        x->attrs[x->nattrs].value = NULL;
        x->state = S_ANAME;
        return buf_byte(x, c);

    case S_ANAME:
        if (c == '=') { if (!buf_byte(x, 0)) return false; x->state = S_AVAL0; return true; }
        if (is_space(c)) { if (!buf_byte(x, 0)) return false; x->state = S_AEQ; return true; }
        if (c == '>' || c == '/') {          /* an attribute without a value */
            if (!buf_byte(x, 0)) return false;
            x->attrs[x->nattrs++].value = "";
            if (c == '>') return start_tag(x, false);
            x->state = S_SLASH;
            return true;
        }
        return buf_byte(x, c);

    case S_AEQ:
        if (is_space(c)) return true;
        if (c == '=') { x->state = S_AVAL0; return true; }
        x->attrs[x->nattrs++].value = "";    /* the next attribute begins */
        x->state = S_INTAG;
        return step(x, c);

    case S_AVAL0:
        if (is_space(c)) return true;
        if (c != '"' && c != '\'') return fail(x, MUI_XML_E_SYNTAX);
        x->quote = (uint8_t)c;
        x->attrs[x->nattrs].value = x->buf + x->len;
        x->state = S_AVAL;
        return true;

    case S_AVAL:
        if (!x->in_entity && (uint8_t)c == x->quote) {
            if (!buf_byte(x, 0)) return false;
            x->nattrs++;
            x->state = S_INTAG;
            return true;
        }
        if (c == '<') return fail(x, MUI_XML_E_SYNTAX);
        if (entity_byte(x, c, &ok)) return ok;
        return buf_byte(x, c);

    case S_SLASH:
        if (c != '>') return fail(x, MUI_XML_E_SYNTAX);
        return start_tag(x, true);

    case S_BANG:                            /* after "<!" */
        if (x->bang == 0 && c == '-') { x->bang = 1; return true; }
        if (x->bang == 1 && c == '-') { x->state = S_COMMENT; x->tail[0] = x->tail[1] = 0; return true; }
        if (x->bang == 0 && c == '[') { x->bang = 2; return true; }
        if (x->bang >= 2 && x->bang < 8) {  /* "CDATA[" */
            static const char word[] = "CDATA[";
            if (c != word[x->bang - 2]) return fail(x, MUI_XML_E_SYNTAX);
            if (++x->bang == 8) { x->state = S_CDATA; x->tail[0] = x->tail[1] = 0; }
            return true;
        }
        if (x->bang == 0) { x->state = S_DECL; return true; }    /* <!DOCTYPE ...> */
        return fail(x, MUI_XML_E_SYNTAX);

    case S_COMMENT:                         /* ends at "-->" */
        if (c == '>' && x->tail[0] == '-' && x->tail[1] == '-') { x->state = S_TEXT; return true; }
        x->tail[0] = x->tail[1];
        x->tail[1] = (uint8_t)c;
        return true;

    case S_CDATA:                           /* text, up to "]]>" */
        if (c == '>' && x->tail[0] == ']' && x->tail[1] == ']') {
            x->state = S_TEXT;
            return true;
        }
        /* hold back up to two bytes, so the closing "]]" never reaches the text */
        if (x->tail[0] && !text_byte(x, (char)x->tail[0])) return false;
        x->tail[0] = x->tail[1];
        x->tail[1] = (uint8_t)c;
        return true;

    case S_PI:                              /* ends at "?>" */
        if (c == '>' && x->tail[0] == '?') { x->state = S_TEXT; return true; }
        x->tail[0] = (uint8_t)c;
        return true;

    case S_DECL:
        if (c == '>') x->state = S_TEXT;
        return true;
    }
    return fail(x, MUI_XML_E_SYNTAX);
}

bool mui_xml_feed(mui_xml_t *x, const char *data, size_t len)
{
    if (x->error) return false;
    for (size_t i = 0; i < len; i++) {
        if (data[i] == '\n') x->line++;
        if (!step(x, data[i])) return false;
    }
    /* Don't hold plain text back until the next '<': hand it over now */
    if (x->state == S_TEXT && !flush_text(x)) return false;
    return true;
}

bool mui_xml_finish(mui_xml_t *x)
{
    if (x->error) return false;
    if (x->state != S_TEXT || x->depth) return fail(x, MUI_XML_E_INCOMPLETE);
    return flush_text(x);
}

const char *mui_xml_error_text(mui_xml_error_t e)
{
    switch (e) {
    case MUI_XML_OK: return "ok";
    case MUI_XML_E_SYNTAX: return "syntax error";
    case MUI_XML_E_TOO_BIG: return "a tag or attribute is too big";
    case MUI_XML_E_TOO_MANY_ATTRS: return "too many attributes";
    case MUI_XML_E_TOO_DEEP: return "elements nest too deeply";
    case MUI_XML_E_MISMATCH: return "an end tag doesn't match";
    case MUI_XML_E_INCOMPLETE: return "the document is unfinished";
    case MUI_XML_E_ABORTED: return "stopped by a handler";
    }
    return "unknown error";
}
