/* MicroPython for the runtime. It runs the `<script>` elements of a document,
 * and it calls Python functions for the events that `onclick="name"` and its
 * siblings name.
 *
 * In a script:
 *
 *   import mgui
 *   def on_ok(widget, event):
 *       mgui.find("title").text = "Clicked"
 *
 * `mgui.find(id)` returns a widget, or None. A widget has these properties:
 * `text`, `x`, `y`, `w`, `h`, `hidden`, `enabled`, `opacity`, `checked`, and
 * `value`. Each works for the widgets that have it, and raises ValueError for
 * the others. `mgui.CLICK`, `mgui.CHANGE`, and `mgui.SUBMIT` name the events. */
#ifndef MG_RT_PY_H
#define MG_RT_PY_H

#include "mgui/mg_rt.h"

/* Starts MicroPython and connects it to the runtime: it installs the script
 * engine and the event dispatcher, and creates the `mgui` module.
 *
 * `heap` is the memory for Python objects, and 16 KB is a workable start.
 * `stack_top` is the address of a local variable in the function that sits
 * highest in your call stack, usually `main()`. MicroPython uses it to find
 * the bottom of the stack for garbage collection. Returns false on failure. */
bool mg_rt_py_init(void *heap, size_t heap_size, void *stack_top);

/* Stops MicroPython. Unload the documents first. */
void mg_rt_py_deinit(void);

/* Runs Python source in the same namespace as the scripts, for example from a
 * console. Returns false if it raises an exception. */
bool mg_rt_py_exec(const char *source);

/* The text of the last exception, or an empty string. */
const char *mg_rt_py_last_error(void);

#endif
