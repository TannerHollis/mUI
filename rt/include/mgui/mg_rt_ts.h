/* TinyScript for the runtime. TinyScript is a tiny language for tiny machines:
 * its interpreter is under 5 KB on a Cortex-M0+. It runs the `<script>`
 * elements whose `type` is "tinyscript", and it calls a script function for the
 * events that `onclick="name"` and its siblings name.
 *
 * TinyScript has integers and nothing else. Strings exist only as literals in
 * `print`, `if`, and function bodies, so a script can't pass a name or a text to a
 * function. This binding works around that:
 *
 *   - Every element with an `id` is a variable that holds its handle, so
 *     `title` in a script is the element `<label id="title">`.
 *   - `begin(h)` starts to collect what `print` writes, and `done()` makes it the
 *     element's text.
 *   - A page change is an attribute, `goto="settings"` or `back`, not a call.
 *
 *   <label id="title">Hello</label>
 *   <button id="ok" onclick="on_ok">OK</button>
 *   <script type="tinyscript"><![CDATA[
 *     var count = 0
 *     func on_ok(w, event) {
 *       count = count + 1
 *       begin(title)
 *       print "Clicked ", count
 *       done()
 *       animate(title, X, 40, 200)
 *     }
 *   ]]></script>
 *
 * The functions are:
 *   get(h, P)             Returns a property. P is X, Y, W, H, HIDDEN, ENABLED,
 *                         OPACITY, CHECKED, or VALUE.
 *   set(h, P, value)      Sets a property. Returns 1, or 0 if the element lacks it.
 *   begin(h), done()      Collect what `print` writes, and set it as the text.
 *   animate(h, P, to, ms) Animates X, Y, W, H, or OPACITY.
 *   after(ms, n)          Calls `on_timer(n)` once. Returns a timer id.
 *   every(ms, n)          Calls `on_timer(n)` again and again.
 *   cancel(timer)         Stops a timer.
 *   remove(h)             Deletes an element.
 *   call(index, arg)      Calls the native at this position of the table that you
 *                         gave `mg_rt_set_natives()`. Returns its number.
 *   log(n)                Sends a number to the log.
 * `CLICK`, `CHANGE`, and `SUBMIT` are the event numbers. `print` outside `begin`
 * goes to the log.
 *
 * TinyScript is licensed under the MIT license. */
#ifndef MG_RT_TS_H
#define MG_RT_TS_H

#include "mgui/mg_rt.h"

/* Starts TinyScript in the memory that you give it, and connects it to the
 * runtime. 2 KB runs small pages, and 4 KB is comfortable. Returns false on
 * failure. */
bool mg_rt_ts_init(void *memory, size_t size);

/* Stops TinyScript. Unload the documents first. */
void mg_rt_ts_deinit(void);

/* Runs script text in the same namespace as the scripts. The text must stay
 * valid for as long as functions that it defines may run. Returns false if it
 * fails, and `mg_rt_ts_last_error()` says why. */
bool mg_rt_ts_exec(const char *source);

/* The text of the last error, or an empty string. */
const char *mg_rt_ts_last_error(void);

#endif
