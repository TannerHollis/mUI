# Script language reference

This page describes the language that `<script type="tinyscript">` elements use, the methods and functions that scripts call, and the table that tools read. To load and run a script, see [Runtime guide](RUNTIME.md#script-a-document).

## The language

Variables hold integers. A string literal, in double quotes or in braces, is a
value that you pass to a function. Braces nest and can hold quotes, so they suit
markup:

```
var n = 0
array hits[4] = 10, 20, 30          # the length is hits[-1], and hits[3] is 0
func bump(by) {
  n = n + by
  hits[n % 4] = hits[n % 4] + 1
  if n > 9 { log("big") } else { log(n) }
}
```

* A statement ends at a newline or a `;`. A function body, and the body of
  an `if` or a `while`, is a string in braces.
* `if`, `elseif`, `else`, `while`, `return`, `print`, `var`, `func`, and `array`
  are the statements. The operators are `+ - * / %`, `& | ^ << >>`, and the
  comparisons `= <> < > <= >=`.
* Equal string literals are the same value, so `if mode = "dark" {...}` compares
  strings. A string is valid until the engine stops.
* Arrays use brackets, as in C: `array a[4]`, `a[i]`, `a[i] = 5`. Index `-1` is
  the length. To pass an array to a function, write `array v` in the function.
* Variables use dynamic scope. A function sees the variables of its caller.
* A function returns the value of `return`, or 0 if it ends without one. A 0 that
  you write to a text member is the text "0", because the language can't tell
  it from a number.
* A script can't crash the device. Dividing by zero, or taking a remainder by zero,
  gives 0. Arithmetic wraps. A shift by too many places gives 0. A `while` loop
  stops the script with the error "stopped" after `TS_LOOP_LIMIT` laps, which
  is 5000 by default. Set it to 0 for no limit.
* A string literal takes room in a pool of `TS_STRING_POOL` bytes, 512 by default.
  An equal literal reuses its room.

## Methods, templates, bindings, handlers, and the store

An element has methods. `template()` makes a copy of a template, which is a
screen with one element that you design outside the script:

```
func on_ask(who, event) {
  var p = template("Popup")
  p.x = 20
  p.title.text = "Stop the pump?"
}
func on_close(who, event) { who.copy.remove() }
```

`template("Name")` puts the copy in the current screen, where the template
places it, and `template("Name", parent)` puts it in `parent`. It returns the
copy, or 0. `p.title` is the part of the copy whose `id` in the template is
`title`, and `who.copy` is the copy that `who` is in. A part whose `id` is the
name of a property, such as `text`, is hidden by the property.

| Method | Does |
|---|---|
| `show()`, `hide()` | Sets `hidden` to 0 or 1. |
| `enable()`, `disable()` | Sets `enabled` to 1 or 0. |
| `remove()` | Deletes the element and everything under it. |
| `clear()` | Deletes everything under the element. |
| `animate("property", to, ms, ease)` | Animates `x`, `y`, `w`, `h`, or `opacity`. `ease` is optional: `"linear"`, `"in"`, `"out"`, `"inout"`, `"overshoot"`, or `"bounce"`. |

A **binding** says that a member follows an expression. You write it once, and
the engine keeps it true:

```
bind progress.value = slider.value
bind clock.text = label.text
bind panel.w = slider.value * 2 + 20
```

The engine evaluates an expression again when something that it reads has
changed, and writes the result to the member if the result changed. Nothing runs
while nothing changes, and there is no timer. A binding re-evaluates when:

- **The user changes an element that it reads.** The element sends a change
  event: a slider, toggle, checkbox, text field, text area, list box, roller,
  radio button, combo box, arc, scroll bar, or tab view. The element's own
  `onchange` handler runs first.
- **A script writes a member of an element that it reads**, with `el.member = v`,
  `set()`, `show()`, `hide()`, `enable()`, or `disable()`.
- **A script runs, and the expression reads a variable or the `store`.** Any
  variable and any `store` key counts as changed after any script code runs: the
  statements of a script outside any function, a handler (an `onclick` function or
  an `on` body), a timer function, and `mui_rt_ts_exec()`.
- **C code calls `mui_rt_changed(obj)`.** The library's setters, such as
  `mui_slider_set()`, are quiet, so call it after you set a value in C that a
  binding reads. Call `mui_rt_changed(NULL)` after C code changes a value in the
  `store`, or removes an element: every binding then runs again.
- **An animation that a script started on an element that it reads ends.** A
  binding doesn't follow an animation frame by frame. To follow one, bind to the
  target value, or call `mui_rt_changed()` from a native function.

The engine does this work in `mui_rt_tick()`, in these steps:

1. It runs the marked bindings in the order of their slots, which is the order of
   the `bind` statements, and a slot that a dropped binding frees is used first.
2. A binding that changes an element marks the bindings that read that element.
   They run in the next round.
3. It repeats until nothing is marked, up to `MUI_RT_TS_BIND_PASSES` (8) rounds in
   one tick. Then it drops the bindings that are still marked, and the log says
   "bind: loop dropped". A cycle with one answer, such as `bind a.x = b.y` and
   `bind b.y = a.x`, settles. A cycle without one, such as `a = b + 1` and
   `b = a + 1`, is dropped.

A binding sees the global variables and the elements, and not the locals of a
function. It can read at most `MUI_RT_TS_BIND_DEPS` (3) different elements, or
`bind` fails and the log says "bind: too many sources". A binding that fails,
or whose element is gone, is dropped, and the log says "bind: dropped". A script
that removes an element drops the bindings that use it at once, before the
script's next statement, so a new element with the same `id` doesn't inherit
them. If C code removes an element, call `mui_rt_changed(NULL)` after it. Up to `MUI_RT_TS_BINDS` (8) can be live. A page change drops them
all. Binding the same member again replaces the old binding.

Earlier versions evaluated every binding on a timer, `MUI_RT_TS_BIND_MS`. That
switch is gone. A firmware that defined it can delete the definition.

An **`on` handler** attaches code to an element without an `onclick` attribute.
The events are `click`, `change`, and `submit`. The body is a function with the
parameters `who` and `event`:

```
on toggle.change { panel.hidden = 1 - toggle.checked }
```

It replaces the handler that the element's attribute names for that event, and
an `on` for the same element and event replaces the earlier one. You can write
`on` anywhere: at the top level, in a function, in an `if`, or in a `while`.
The body becomes a function the first time that the event arrives, so a syntax
error in the body shows in the log then, not when `on` runs. When the event
arrives, the body sees the global variables, and not the locals of the function
that attached it. A function that runs `on` again each time that it runs
attaches a new copy each time, and each copy takes a few dozen bytes until the
page unloads. Call `on` once where you can, and keep the state in variables.

The **store** keeps numbers that outlive a page. A page change throws away every
script variable, so keep settings here:

```
store.volume = 30
slider.value = store.get("volume", 50)     # 50 if there is no volume yet
```

You provide the storage with `mui_rt_ts_set_store()`: a table in RAM, or flash.
A key that isn't there reads as 0. The store holds numbers only. Without a
store, the name `store` doesn't exist.

### Leave out what you don't use

Each feature has a switch. A firmware that doesn't use a feature turns it off,
and the code goes away. The sizes are for a Cortex-M0+ with GCC 13 and `-Os`,
with the runtime, two tags, and the engine. They are exact figures that the
`size_engine_m0.cmake` script measured on commit `1f2c541`, with one switch off
at a time:

| Switch | Turns off | Flash it saves | RAM it saves |
|---|---|---|---|
| `TS_METHODS=0` | Methods and templates | 932 B | 0 B |
| `TS_BIND=0` | `bind` | 1,632 B | 272 B |
| `TS_ON=0` | `on` | 700 B | 4 B |
| `MUI_RT_TS_STORE=0` | `store` | 252 B | 8 B |

With every feature on, the firmware is 45,970 B of flash and 5,084 B of RAM,
with the core included. With the optional features off, it is 41,594 B and
4,788 B. That build turns off the four switches in the table, and also sets
`MUI_RT_PROPS_EXTRA=0`, `MUI_RT_WATCH=0`, `MUI_RT_THEME=0`,
`MUI_CFG_PANEL_NONE=0`, and the three touch options of the core. The test `rt_ts` tests the features, and `size_ts_m0`
and `size_ts_lean_m0` check both sizes against a budget.

## The script functions

An element is a value with members. A name that no variable has is looked up as
an element `id`, so `title` in the script above is `<label id="title">`. Read and
write the properties with a dot:

```
title.text = "Hello"
if slider.value > 50 { warning.hidden = 0 }
box.x = box.x + 8
```

A handler's first parameter is the element that sent the event, so
`func on_tap(who, event) { who.hidden = 1 }` hides the button that you tapped.
For an element that the script creates later, call `find("id")`. The element is a
pointer, and every use checks that it is still in the tree, so a deleted element
is an error, not a crash. A deleted element's memory can belong to a new element
later, so don't keep an element in a variable across a `remove()`.

| Function | Does |
|---|---|
| `get(element, "property")` | Returns a number property, like `element.property`. Use it when the property name is a variable. |
| `set(element, "property", value)` | Sets a property, like `element.property = value`. |
| `find("id")` | Returns an element, or 0. |
| `template("Name", parent)` | Makes a copy of a template and returns it, or 0. Without `parent`, the copy goes into the current screen. |
| `animate(element, "property", to, ms)` | Animates `"x"`, `"y"`, `"w"`, `"h"`, or `"opacity"`. |
| `remove(element)` | Deletes an element and everything under it. `element.remove()` does the same. |
| `navigate("page")` | Shows another page after the handler returns. |
| `back()` | Returns to the previous page. |
| `after(ms, "function")` | Calls a function once after a delay. Returns a timer id. |
| `every(ms, "function")` | Calls a function again and again. Returns a timer id. |
| `cancel(timer)` | Stops a timer. |
| `call("native", argument)` | Calls a function in your C code, and returns its number. The argument is a number or a string. |
| `log(value)` | Sends a number or a string to the firmware's log. |
| `begin()` and `text()` | Build a string. `print` writes into a buffer after `begin()`, and `text()` returns what it wrote. Pass it to a function at once, because the next `begin()` replaces it. |
| `CLICK`, `CHANGE`, `SUBMIT` | The event numbers that a handler receives. |

The properties are `text` (label, button, text field; reading it fills one buffer, so use it before you read another), `x`, `y`, `w`, `h`,
`hidden`, `enabled`, `opacity`, `checked` (checkbox, toggle), and `value`
(slider, progress bar). A property that an element lacks is an error, and the
function returns 0 and writes to the log.

A handler is a function that takes the element and the event number. An error in
a script or a handler is reported through `mui_rt_ts_last_error()` and the log,
and doesn't stop the program. Outside `begin()`, `print` writes to the log.


## The table of the script language

`mui_rt_lang.h` describes the script language as plain C data: the keywords, the
built-in functions, the element methods, and the events. A tool reads it to
offer completion and help. Each function and method has parameter names and
kinds, how many parameters are required, a result kind, a one-line
description, and a flag for whether the static C export supports it. The
members of an element are in the [table of tags and properties](RUNTIME_TAGS.md#the-table-of-tags-and-properties), the rows of kind
`MUI_RT_SCHEMA_MEMBER`.

To use it, add `rt/include` to your include path and compile
`rt/src/mui_rt_lang.c`. Call `mui_rt_lang_keyword_count()` and
`mui_rt_lang_keyword()`, and the matching functions for functions, methods, and
events. A test in `test_rt_ts.c` reads the engine's source and checks that
every keyword, function, and method is in the table, and that the table has
nothing the engine lacks, so a new builtin fails the build until you add its
row. Set `MUI_RT_LANG` to 0 to leave the table out. A firmware doesn't link the
table unless it calls it.
