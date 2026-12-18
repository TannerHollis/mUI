/* A study prototype of a smaller screen loader. It is not part of the runtime:
 * nothing links it except the size measurement in this folder. See
 * docs/LOADER_STUDY.md.
 *
 * Studio resolves everything ahead of time: tags become numbers, styles become
 * fields to copy, sizes become pixels. The device only calls the constructors
 * and setters of the core library. */
#ifndef PROTO_LOADER_H
#define PROTO_LOADER_H

#include "mui/mui.h"

/* 1: one record per element, with a fixed head. 2: a stream of small operations. */
#ifndef PROTO_FORMAT
#define PROTO_FORMAT 2
#endif

#ifndef MUI_RT_THEME
#define MUI_RT_THEME 1          /* `theme` on the root, as in today's runtime */
#endif

#define PROTO_DEPTH 8           /* How deep elements nest. Studio refuses deeper screens. */
#define PROTO_BUF 128           /* The longest record or operation. Studio refuses longer ones. */

/* Creates one element under `parent` from its typed arguments at `args`.
 * Stores the element in `*out`, or NULL when memory runs out, and returns the
 * first byte after the arguments. */
typedef const uint8_t *(*proto_create_t)(mui_obj_t *parent, const uint8_t *args, mui_obj_t **out);

/* A tag: its constructor, and for a container, how a child's place is read */
typedef struct {
    proto_create_t create;
    const uint8_t *(*place)(mui_obj_t *child, const uint8_t *args);
} proto_tag_t;

/* Finds a font by name, as `mui_rt_set_resolver()` does today */
typedef const void *(*proto_resolve_t)(char kind, const char *name);

typedef struct proto_doc proto_doc_t;
typedef struct { const char *name; mui_event_cb_t cb; } proto_handler_t;

/* The tags, by the number that Studio gives each. A NULL slot is a tag that the firmware leaves out. */
void proto_register(const proto_tag_t *const *tags, uint8_t count);
void proto_set_resolver(proto_resolve_t resolve);
void proto_set_handlers(const proto_handler_t *table, uint8_t count);
proto_doc_t *proto_load(mui_obj_t *parent, const mui_asset_t *asset, uint32_t size);
void proto_unload(proto_doc_t *doc);
mui_obj_t *proto_find(const proto_doc_t *doc, const char *id);

/* The tags of the prototype */
extern const proto_tag_t proto_tag_mui, proto_tag_panel, proto_tag_label, proto_tag_button, proto_tag_row;

#endif
