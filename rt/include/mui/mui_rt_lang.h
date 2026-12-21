/* SPDX-License-Identifier: Apache-2.0 */
/* A table that describes `muis`, the script language: its keywords, built-in
 * functions, element methods, and events. A tool such as mUI Studio reads it
 * to offer completion and help, and doesn't keep its own list. The members of
 * an element are in the table in `mui_rt_schema.h`, the rows of kind
 * `MUI_RT_SCHEMA_MEMBER`.
 *
 * The table is plain C data with no dependencies. To use it, add `rt/include`
 * to your include path and compile `rt/tools/mui_rt_lang.c`. A test checks the
 * table against the engine, so the two can't drift apart. Set `MUI_RT_LANG` to
 * 0 to leave the table out. */
#ifndef MUI_RT_LANG_H
#define MUI_RT_LANG_H

#include <stddef.h>
#include <stdint.h>

#ifndef MUI_RT_LANG
#define MUI_RT_LANG 1
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* The kind of a value, for a parameter or a result. */
typedef enum {
    MUI_RT_LANG_NONE,           /* No value. */
    MUI_RT_LANG_NUMBER,
    MUI_RT_LANG_TEXT,           /* A string. */
    MUI_RT_LANG_ELEMENT,        /* An element, from `find()` or an id. */
    MUI_RT_LANG_NAME,           /* A function, by its name. */
    MUI_RT_LANG_ANY             /* A number or text. */
} mui_rt_lang_kind_t;

#define MUI_RT_LANG_PARAMS_MAX 4

typedef struct {
    const char *name;
    const char *doc;            /* One line. */
    uint8_t export_ok;          /* 1 if the static C export supports it, 0 if only the runtime does. */
} mui_rt_lang_keyword_t;

/* A function or a method. For a method, the element is the first parameter
 * and the table doesn't list it. */
typedef struct {
    const char *name;
    const char *doc;            /* One line. */
    const char *param[MUI_RT_LANG_PARAMS_MAX];
    uint8_t kind[MUI_RT_LANG_PARAMS_MAX];   /* mui_rt_lang_kind_t */
    uint8_t count;              /* The number of parameters. */
    uint8_t required;           /* How many of them you must give. The rest are optional. */
    uint8_t result;             /* mui_rt_lang_kind_t */
    uint8_t export_ok;          /* 1 if the static C export supports it, 0 if only the runtime does. */
} mui_rt_lang_func_t;

typedef struct {
    const char *name;           /* The name of the event, such as "click". */
    const char *attribute;      /* The attribute in a document, such as "onclick". */
    const char *constant;       /* The script constant for the event, or NULL if it has none. */
    const char *properties;     /* What a handler can read for this event, such as "who.choice", or NULL. */
    const char *doc;
} mui_rt_lang_event_t;

/* Each list has a `_count()` function and an accessor that takes an index below
 * the count and returns NULL beyond it. The data is constant, and you can call
 * these functions from any context. */
size_t mui_rt_lang_keyword_count(void);
const mui_rt_lang_keyword_t *mui_rt_lang_keyword(size_t index);   /* NULL if out of range */
size_t mui_rt_lang_function_count(void);
const mui_rt_lang_func_t *mui_rt_lang_function(size_t index);
size_t mui_rt_lang_method_count(void);
const mui_rt_lang_func_t *mui_rt_lang_method(size_t index);
size_t mui_rt_lang_event_count(void);
const mui_rt_lang_event_t *mui_rt_lang_event(size_t index);

#ifdef __cplusplus
}
#endif
#endif
