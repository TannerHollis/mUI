/* The script engine for the runtime. It runs the `<script>` elements whose
 * `type` is "tinyscript", and it calls a script function for the events that
 * `onclick="name"` and its siblings name.
 *
 * The language is a fork of TinyScript, a tiny language for tiny machines. The
 * fork lives in `rt/ts` and changes whatever mUI needs. Its interpreter is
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
 * An element also has methods:
 *   show(), hide(), enable(), disable()
 *   remove()                  Deletes the element and everything under it.
 *   clear()                   Deletes everything under the element.
 *   animate("prop", to, ms, ease)  `ease` is optional.
 * You design a template as a screen with one element, not in the script. Reach
 * an element of a copy by its `id` there: `r.title.text = "Pump"`. In a
 * handler, `who.copy` is the copy that `who` is in, so `who.copy.remove()`
 * deletes a row from its own button.
 *
 * `bind box.w = slider.value * 2` keeps the expression. The engine evaluates it
 * again when an element that it reads changes (the user changed it, a script
 * wrote one of its members, or your code called `mui_rt_changed()`), or after a
 * script ran if it reads a variable, and it writes a changed result to the
 * member. `mui_rt_tick()` does this work. A binding sees the global variables and
 * the elements, not the locals of a function. One that fails, whose element is
 * gone, or that never settles, is dropped, and the log says so.
 *
 * `on box.click { ... }` runs the body when the event happens. `click`, `change`,
 * and `submit` are the events. The body is a function with two parameters, named
 * `who` and `event`.
 *
 * `store.volume = 30` and `x = store.volume` keep numbers in the store that you give
 * `mui_rt_ts_set_store()`. A missing key reads as 0.
 *
 * Each of these costs code, and a small firmware can leave it out: define
 * `TS_METHODS`, `TS_BIND`, `TS_ON`, or `MUI_RT_TS_STORE` as 0.
 *
 * The functions that a script can call:
 *   get(h, "prop")            Returns a number property. `h.prop` does the same, and
 *                             `get` takes a name that your script computes.
 *   set(h, "prop", value)     Sets a property. The value is a number or a string.
 *                             Returns 1, or 0 if the element lacks the property.
 *   find("id")                Returns the handle of an element, or 0.
 *   template("Row")           Makes a copy of the template `Row` in the current
 *                             screen, where the template places it, and returns
 *                             it, or 0. `template("Row", box)` puts it in `box`.
 *   animate(h, "prop", to, ms)  Animates "x", "y", "w", "h", or "opacity".
 *   remove(h)                 Deletes an element.
 *   navigate("page")          Shows a page. `back()` returns to the last one.
 *   after(ms, "function")     Calls `function()` once. Returns a timer id.
 *   every(ms, "function")     Calls `function()` again and again.
 *   cancel(timer)             Stops a timer.
 *   call("native", arg)       Calls a native function that you gave
 *                             `mui_rt_set_natives()`. The argument is a number or a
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
 * to a function at once. A string literal is valid until `mui_rt_ts_deinit()`.
 *
 * Variables use dynamic scope: a function sees the variables of the function that
 * called it. Call these functions from the main context, which also runs `mui_rt_tick()` and
 * the input functions, and never from an interrupt. */
#ifndef MUI_RT_TS_H
#define MUI_RT_TS_H

#include "mui/mui_rt.h"

/* Starts the engine in the memory that you give it, and connects it to the
 * runtime. 2 KB runs small pages, and 4 KB is comfortable. Returns false on
 * failure. Call it once, after `mui_init()`. */
bool mui_rt_ts_init(void *memory, size_t size);

/* The firmware's store of numbers, for `store.volume = 30` and `x = store.volume`
 * in a script. A key that `get` doesn't find reads as 0, and
 * `store.get("key", fallback)` gives you another default. The firmware decides
 * where the numbers live: in a table in RAM, or in flash. `get` and `set` return
 * false on failure. Pass NULL to remove the store. The structure must stay valid.
 * Without a store, the name `store` doesn't exist in a script. */
typedef struct {
    bool (*get)(const char *key, int32_t *value);
    bool (*set)(const char *key, int32_t value);
} mui_rt_ts_store_t;

/* Sets the storage for `store`. Call it from the main loop, before you load a
 * document. */
void mui_rt_ts_set_store(const mui_rt_ts_store_t *store);

/* Stops the engine. Unload the documents first. */
void mui_rt_ts_deinit(void);

/* Runs script text in the same namespace as the scripts. The text must stay
 * valid for as long as functions that it defines may run. Returns false if it
 * fails, and `mui_rt_ts_last_error()` says why. */
bool mui_rt_ts_exec(const char *source);

/* The text of the last error, or an empty string. */
const char *mui_rt_ts_last_error(void);

#endif
