/* SPDX-License-Identifier: Apache-2.0 */
/* Lists the elements of a screen's markup for the script compiler. It is for tools
 * that compile scripts, such as Studio. It needs `mui_xml.c` and `malloc()`. */
#ifndef MUI_SC_XML_H
#define MUI_SC_XML_H

#include "mui/mui_sc.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    mui_sc_element_t *list;     /* In document order. */
    size_t count;
    char error[96];
    int line;                   /* Of the error. */
} mui_sc_elements_t;

/* Adds to `elements` the `id` and tag of every element that has an `id`, with
 * `screen` as its screen number, 1 to 255. Zero `elements` before the first
 * call, and call it once for each screen. Returns false if the markup is wrong or
 * memory runs out. It keeps no global state, so you can call it from any
 * thread. */
bool mui_sc_elements_from_xml(const char *text, size_t len, int screen, mui_sc_elements_t *elements);

/* Reads the markup of a template: adds its elements that have an `id` to
 * `parts`, as above, and writes the tag of its one element to `tag`. Returns
 * false if the markup is wrong, if it doesn't hold exactly one element, or if
 * memory runs out. Use the three as a `mui_sc_template_t`. */
bool mui_sc_template_from_xml(const char *text, size_t len, char tag[32], mui_sc_elements_t *parts);

/* Frees the list and its strings. Call it from the thread that owns the list. */
void mui_sc_elements_free(mui_sc_elements_t *elements);

#ifdef __cplusplus
}
#endif
#endif
