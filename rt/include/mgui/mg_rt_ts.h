/* The script engine for the runtime. It runs the `<script>` elements whose
 * `type` is "tinyscript", and it calls a script function for the events that
 * `onclick="name"` and its siblings name.
 *
 * The language is a fork of TinyScript, a tiny language for tiny machines. The
 * fork lives in `rt/ts` and changes whatever mgui needs. Its interpreter is
 * about 5 KB on a Cortex-M0+. Variables hold integers, and a string literal is
 * a value that you pass to a function. Arrays use brackets, as in C.
 *
 *   <label id="title">Hello</label>
 *   <button onclick="on_ok">OK</button>
 *   <script type="tinyscript"><![CDATA[
 *     var count = 0
 *     array hits[3] = 0, 0, 0
 *     func on_ok(who, event) {
 *       count = count + 1
 *       hits[count % 3] = hits[count % 3] + 1
 *       begin()
 *       print "Clicked ", count, " times"
 *       title.text = text()
 *     }
 *   ]]></script>
 *
 * An element is a value with members. A name that no variable has is looked up
 * as an element `id`, so `title` above is `<label id="title">`, and
 * `title.text = "Hi"` and `if box.w > 10 {...}` read and write its properties.
 * The properties are `text`, `x`, `y`, `w`, `h`, `hidden`, `enabled`, `opacity`,
 * `checked`, and `value`. A handler's first parameter is the element that sent
 * the event, so `who.hidden = 1` works. `find("id")` returns an element for a
 * variable, and 0 if there is none. A member of something that isn't a live
 * element, or a property that the element lacks, is an error.
 *
 * The functions that a script can call:
 *   get(h, "prop")            Returns a number property. `h.prop` does the same, and
 *                             `get` takes a name that your script computes.
 *   set(h, "prop", value)     Sets a property. The value is a number or a string.
 *                             Returns 1, or 0 if the element lacks the property.
 *   find("id")                Returns the handle of an element, or 0.
 *   animate(h, "prop", to, ms)  Animates "x", "y", "w", "h", or "opacity".
 *   append("parent", xml)     Adds the elements that the XML text describes to
 *                             the element with this id. Returns 1 or 0.
 *   remove(h)                 Deletes an element.
 *   navigate("page")          Shows a page. `back()` returns to the last one.
 *   after(ms, "function")     Calls `function()` once. Returns a timer id.
 *   every(ms, "function")     Calls `function()` again and again.
 *   cancel(timer)             Stops a timer.
 *   call("native", arg)       Calls a native function that you gave
 *                             `mg_rt_set_natives()`. The argument is a number or a
 *                             string. Returns the native's number.
 *   log(value)                Sends a number or a string to the log.
 *   begin(), text()           Build a string. `print` writes into a buffer after
 *                             `begin()`, and `text()` returns what it wrote.
 * `CLICK`, `CHANGE`, and `SUBMIT` are the event numbers. A `print` outside
 * `begin()` goes to the log.
 *
 * Two attributes change a page with no script: `<button goto="settings">`
 * and `<button back>`.
 *
 * A string that `text()` returns is valid until the next `begin()`, so pass it
 * to a function at once. A string literal is valid until `mg_rt_ts_deinit()`.
 *
 * Variables use dynamic scope: a function sees the variables of the function that
 * called it. Call these functions from the thread that runs `mg_rt_tick()` and
 * the input functions, and never from an interrupt. */
#ifndef MG_RT_TS_H
#define MG_RT_TS_H

#include "mgui/mg_rt.h"

/* Starts the engine in the memory that you give it, and connects it to the
 * runtime. 2 KB runs small pages, and 4 KB is comfortable. Returns false on
 * failure. Call it once, after `mg_init()`. */
bool mg_rt_ts_init(void *memory, size_t size);

/* Stops the engine. Unload the documents first. */
void mg_rt_ts_deinit(void);

/* Runs script text in the same namespace as the scripts. The text must stay
 * valid for as long as functions that it defines may run. Returns false if it
 * fails, and `mg_rt_ts_last_error()` says why. */
bool mg_rt_ts_exec(const char *source);

/* The text of the last error, or an empty string. */
const char *mg_rt_ts_last_error(void);

#endif
