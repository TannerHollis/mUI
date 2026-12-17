/* A small streaming XML parser. It needs no heap and no file system. You feed
 * it bytes in chunks of any size, and it calls your handler for each element.
 *
 * The parser accepts the XML that user interfaces need: elements, attributes
 * in single or double quotes, text, comments, CDATA sections, processing
 * instructions, and the five standard entities plus numeric references. An
 * attribute without a value, such as `<button disabled>`, has the value "".
 * It doesn't read DTDs or namespaces. It checks that end tags match. */
#ifndef MG_XML_H
#define MG_XML_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Sizes of the parser's fixed buffers. Set them for your product. */
#ifndef MG_XML_BUF_MAX
#define MG_XML_BUF_MAX 384          /* A tag's name, attribute names, and attribute values. */
#endif
#ifndef MG_XML_ATTR_MAX
#define MG_XML_ATTR_MAX 16          /* Attributes on one element. */
#endif
#ifndef MG_XML_DEPTH_MAX
#define MG_XML_DEPTH_MAX 16         /* How deep elements can nest. */
#endif
#ifndef MG_XML_TEXT_MAX
#define MG_XML_TEXT_MAX 64          /* Text reaches the handler in pieces of up to this size. */
#endif

typedef enum {
    MG_XML_OK,
    MG_XML_E_SYNTAX,                /* A character that doesn't belong. */
    MG_XML_E_TOO_BIG,               /* A tag or attribute doesn't fit `MG_XML_BUF_MAX`. */
    MG_XML_E_TOO_MANY_ATTRS,
    MG_XML_E_TOO_DEEP,
    MG_XML_E_MISMATCH,              /* An end tag doesn't match its start tag. */
    MG_XML_E_INCOMPLETE,            /* The input ended inside an element. */
    MG_XML_E_ABORTED                /* A handler returned false. */
} mg_xml_error_t;

typedef struct { const char *name; const char *value; } mg_xml_attr_t;

/* Every handler returns true to go on, or false to stop the parse. The
 * strings are valid only during the call. Text arrives in pieces, with
 * entities already decoded to UTF-8. */
typedef struct {
    bool (*start)(void *user, const char *tag, const mg_xml_attr_t *attrs, uint8_t count);
    bool (*end)(void *user, const char *tag);
    bool (*text)(void *user, const char *text, uint16_t len);
} mg_xml_handler_t;

typedef struct {
    const mg_xml_handler_t *handler;
    void *user;
    mg_xml_error_t error;
    uint16_t line;                  /* The line where the error happened, from 1. */
    /* private */
    uint8_t state, quote, nattrs, depth, in_entity, ent_len, tail[3], bang;
    uint16_t len, tlen;
    uint16_t stack[MG_XML_DEPTH_MAX];
    mg_xml_attr_t attrs[MG_XML_ATTR_MAX];
    char buf[MG_XML_BUF_MAX], tbuf[MG_XML_TEXT_MAX], ent[12];
} mg_xml_t;

/* Prepares a parser. Calling it again starts a new document. */
void mg_xml_init(mg_xml_t *x, const mg_xml_handler_t *handler, void *user);

/* Parses a chunk. Returns false on the first error, and `x->error` and
 * `x->line` say what and where. After an error, the parser ignores more input. */
bool mg_xml_feed(mg_xml_t *x, const char *data, size_t len);

/* Call it after the last chunk. Returns false if the document is unfinished. */
bool mg_xml_finish(mg_xml_t *x);

/* Returns a short description of a parse error. Call it from any context. */
const char *mg_xml_error_text(mg_xml_error_t error);

#endif
