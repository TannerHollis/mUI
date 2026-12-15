/* Elk for the runtime. Elk is a very small JavaScript subset, so it is the
 * scripting engine for the smallest targets. It runs the `<script>` elements
 * whose `type` is "javascript", and it calls JavaScript functions for the
 * events that `onclick="name"` and its siblings name.
 *
 * Elk has no objects that hold native data, so a widget is its `id` string:
 *
 *   let on_ok = function(id, event) {
 *     set("title", "text", "Clicked");
 *     set("bar", "value", get("bar", "value") + 10);
 *   };
 *
 * `get(id, property)` and `set(id, property, value)` use the property names
 * that `mg_rt_prop_get()` lists. `CLICK`, `CHANGE`, and `SUBMIT` are the event
 * numbers.
 *
 * `str(value)` turns a number into text, because Elk can't add a number to a
 * string. Elk compares only numbers and strings, so test a flag with `if (flag)`.
 * Elk has no arrays, closures, `while`, `var`, or `function name() {}`
 * declarations: write `let name = function() {};`. See its README for the rest.
 *
 * Elk is licensed under AGPLv3 or a commercial license from Cesanta. The rest of
 * the library doesn't depend on it, so the license applies only if you build
 * this file. */
#ifndef MG_RT_ELK_H
#define MG_RT_ELK_H

#include "mgui/mg_rt.h"

/* Starts Elk in the memory that you give it, and connects it to the runtime.
 * Elk keeps all of its objects in this one block. 4 KB runs small pages, and
 * 8 KB is comfortable. Returns false on failure. */
bool mg_rt_elk_init(void *memory, size_t size);

/* Stops Elk. Unload the documents first. */
void mg_rt_elk_deinit(void);

/* Runs JavaScript in the same namespace as the scripts. Returns false if it
 * fails, and `mg_rt_elk_last_error()` says why. */
bool mg_rt_elk_exec(const char *source);

/* The text of the last error, or an empty string. */
const char *mg_rt_elk_last_error(void);

#endif
