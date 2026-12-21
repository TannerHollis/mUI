/* SPDX-License-Identifier: Apache-2.0 */
/* A table of every tag, attribute, member, and event that a document can use.
 * The runtime and tools such as mUI Studio read the same table, so a tool
 * never keeps its own copy of the list.
 *
 * The table is plain C data with no dependencies, so a C++ program can include
 * this header and compile `rt/tools/mui_rt_schema.c` into its own build. Add that
 * file and `rt/include` to your include path. The table lists every tag,
 * whether or not your firmware registers it. */
#ifndef MUI_RT_SCHEMA_H
#define MUI_RT_SCHEMA_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    MUI_RT_SCHEMA_ATTR,         /* An attribute in the document. */
    MUI_RT_SCHEMA_MEMBER,       /* A member that a script reads and writes, as in `title.text`. */
    MUI_RT_SCHEMA_EVENT,        /* An attribute that names a handler. */
    MUI_RT_SCHEMA_RULE,         /* A property that a rule in a `<style>` element can set, as in `.danger { bg: red }`. */
    MUI_RT_SCHEMA_SENDS         /* An event that the element sends: `name` is "click", "change", or "submit". */
} mui_rt_schema_kind_t;

typedef enum {
    MUI_RT_SCHEMA_NUMBER,
    MUI_RT_SCHEMA_BOOL,
    MUI_RT_SCHEMA_TEXT,
    MUI_RT_SCHEMA_COLOR,
    MUI_RT_SCHEMA_SIZE,         /* Pixels, or a percentage such as "50%". */
    MUI_RT_SCHEMA_CHOICE        /* One of the words in `choices`. */
} mui_rt_schema_type_t;

#define MUI_RT_SCHEMA_RW 0
#define MUI_RT_SCHEMA_READ_ONLY 1       /* A script can read it but not write it. */
#define MUI_RT_SCHEMA_WRITE_ONLY 2      /* A script can write it but not read it, because the widget has no getter. */

typedef struct {
    const char *tag;            /* A tag name, or "*" for every tag. */
    const char *name;
    uint8_t kind;               /* mui_rt_schema_kind_t */
    uint8_t type;               /* mui_rt_schema_type_t */
    uint8_t access;             /* A member's access: `MUI_RT_SCHEMA_RW`, `_READ_ONLY`, or `_WRITE_ONLY`. */
    const char *choices;        /* Words separated by commas for `MUI_RT_SCHEMA_CHOICE`, else NULL. */
    const char *parent;         /* Tags separated by commas. The attribute applies only to a child of one of them, such as "row,column". NULL means any parent. */
    const char *def;            /* The value that the runtime uses when the attribute is absent, as text. It is "" when the style or the content decides, or when there is none. Never NULL. */
    const char *range;          /* The valid values, such as "0..255", or NULL if the type says it all. A value outside it becomes the nearest end of the range, without a log line. */
} mui_rt_schema_row_t;

/* Returns the number of rows. */
size_t mui_rt_schema_count(void);

/* Returns a row, or NULL if `index` is out of range. The table never changes. */
const mui_rt_schema_row_t *mui_rt_schema_at(size_t index);

/* Returns true if `name` is a tag in the table. */
int mui_rt_schema_has_tag(const char *name);

#ifdef __cplusplus
}
#endif
#endif
