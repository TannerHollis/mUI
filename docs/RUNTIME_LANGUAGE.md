# Script language reference

This page describes `muis`, the language of `<script type="muis">` elements,
what scripts can call, and the table that tools read. `muis` is typed and has
the syntax of C. A tool on your computer compiles it, and the device runs the
result. To run scripts, see [Runtime guide](RUNTIME.md#script-a-document).

## The language

```c
persist int limit = 30;                  // survives power-off
static int count = 0;                    // lasts while the program runs

void on_save(button *self) {             // <button onclick="on_save">
    char text[24];
    count += 1;
    format(text, "%d saves", count);
    status->text = text;                 // the element with id="status"
    status->hidden = count > limit;
}
```

The types are `int`, `float`, `bool`, `char`, `struct`, arrays, pointers to
variables, and pointers to elements, such as `label *`. For the rules of each,
see [The language](SCRIPT_LANGUAGE_DESIGN.md#the-language). The compiler checks
types, element ids, and member names, so a mistake fails the build and not the
device.

A script holds variables and functions. To run code when a screen loads, define
`void on_open(void)` in its script. It runs after the screen's variables are set,
and before its `bind` statements first run. `void on_close(void)` runs before the
screen goes away, but not when your C code unloads the document itself. Only a
screen's script has these two: in the root script or a template's script, they
are a build error. A text that a script writes to an element holds at most 63
bytes. A variable of a screen that isn't `static`
or `persist` starts again each time the screen loads.

## Methods, templates, bindings, handlers, and the store

A handler is the function that an `onclick`, `onchange`, or `onsubmit`
attribute names. It takes nothing, or the element that sent the event:
`void on_ok(button *self)`.

Every `id` of the screen is a name in its script. The members are `x`, `y`,
`w`, `h`, `hidden`, `enabled`, `opacity`, `checked`, `value`, `selected`, and
`text`. A `dialog` also has `choice`, the number of the button that the user
pressed, starting at 0, or -1 for Esc. You can't write it. The methods are
these:

| Method | Does |
|---|---|
| `e->remove()` | Deletes the element and everything under it. |
| `e->clear()` | Deletes everything under the element. |
| `e->items("a\|b\|c")` | Sets the rows of a list box, roller, or combo box. |
| `e->push(series, v)`, `e->set_point(series, i, v)`, `e->point(series, i)` | Write and read the values of a chart. |
| `e->focus()` | Gives the element the focus. |
| `e->on("click", f)`, `e->off("click")` | Attaches or detaches the handler of `"click"`, `"change"`, or `"submit"`. `f` takes nothing, or the element. |
| `e->get(name)`, `e->set(name, value)` | Reads or writes a number member whose name is a text. The compiler can't check the name: a member that the element lacks reads 0. |
| `e->animate("x", to, ms, "inout")` | Changes `x`, `y`, `w`, `h`, or `opacity` over time. The easing is optional: `"linear"`, `"in"`, `"out"` (the default), `"inout"`, `"overshoot"`, or `"bounce"`. The last two need `MUI_CFG_EASING_EXTRA`. Another name is a build error. |

A **template** is a screen with one element. `template("Name")` makes a copy in
the current screen, and `template("Name", e)` makes it in `e`. It returns a
`Name *`, or `NULL` if it can't. See
[Add copies of templates](SCRIPT_LANGUAGE_DESIGN.md#add-copies-of-templates).

A **binding** keeps a member equal to an expression. Write it outside every
function: `bind bar->value = level->value;`. See
[Keep a member up to date with `bind`](SCRIPT_LANGUAGE_DESIGN.md#keep-a-member-up-to-date-with-bind).

To keep a value when the power is off, declare it `persist`. You give the
engine the `load` and `save` functions that store it.

A `board` function is a C function of your firmware that a script calls, such
as `board int backlight(int percent);`. See
[The board interface](SCRIPT_LANGUAGE_DESIGN.md#the-board-interface).

### Leave out what you don't use

| Switch | Turns off |
|---|---|
| `MUI_SC_FLOAT=0` | `float`, and the soft-float code |
| `MUI_SC_ASSETS=0` | The `asset` functions |
| `MUI_SC_STRINGS=0`, `MUI_SC_TEMPLATES=0`, `MUI_SC_ATTACH=0`, `MUI_SC_LISTS=0`, `MUI_SC_ARRAYS=0` | Groups of the language: see [Leave out parts of the language](RUNTIME.md#leave-out-parts-of-the-language) |

A Cortex-M0+ firmware at `-Os` with the core, the runtime, the tags of one
screen, the engine, 1 KB of script memory, and a pool of 4 KB links to these
sizes. RAM leaves out the pool, which you size for your screens: see
[Memory](RUNTIME.md#memory). The "lean" rows also turn off `MUI_SC_ASSETS`, the
optional runtime properties, watching, themes, and the touch options.

| Build | Flash | RAM | Test |
| --- | --- | --- | --- |
| Full | 42,220 B | 3,248 B | `size_muis_m0` |
| Lean | 40,644 B | 3,224 B | `size_muis_lean_m0` |
| Full, no `float` | 37,080 B | 3,248 B | `size_muis_nofloat_m0` |
| Lean, no `float` | 35,316 B | 3,224 B | `size_muis_lean_nofloat_m0` |
| Full, groups and assets off | 37,900 B | 3,220 B | `size_muis_groups_off_m0` |
| Full, groups and assets off, no `float` | 33,260 B | 3,220 B | `size_muis_groups_off_nofloat_m0` |
| Full, LTO | 36,592 B | 3,156 B | `size_muis_lto_m0` |
| Full, LTO, no `float` | 31,481 B | 3,156 B | `size_muis_lto_nofloat_m0` |

## The script functions

| Function | Does |
|---|---|
| `template("Name", e)` | Makes a copy of a template, or returns `NULL`. `e` is optional. |
| `find("id")` | Returns the element, or `NULL`. |
| `event_source()`, `event_stop()` | The element where the event started, or `NULL` if it has no `id`, and stops the event at it. |
| `after(ms, f)`, `every(ms, f)` | Runs `void f(void)` once, or again and again. Returns a timer. |
| `cancel(timer)` | Stops a timer. |
| `navigate("name")`, `back()` | Changes the screen after the handler returns. |
| `print(value)` | Writes to the log. |
| `format(dst, "...", values)` | Writes text into a `char` array. |
| `millis()` | Milliseconds since the scripts started, counted by `mui_rt_tick()`. |
| `len(a)` | The number of items in an array. |
| `strlen`, `strcmp`, `strcpy`, `strcat`, `parse_int` | Work on text. |
| `asset()`, `asset_size()`, `asset_read()`, and the others | Read [data assets](RUNTIME.md#data-assets). |

A script that uses a `NULL` element, or an index past the end of an array, stops
the function that runs, and the log says why. The program goes on. A loop that
runs past `step_limit` steps stops the same way.

## The table of the script language

`mui_rt_lang.h` describes `muis` as plain C data: the keywords, the built-in
functions, the element methods, and the events. A tool reads it to offer
completion and help. Each function and method has parameter names and kinds,
how many parameters are required, a result kind, a one-line description, and a
flag for whether the static C export supports it. The members of an element are
in the [table of tags and properties](RUNTIME_TAGS.md#the-table-of-tags-and-properties),
the rows of kind `MUI_RT_SCHEMA_MEMBER`.

To use it, add `rt/include` to your include path and compile
`rt/src/mui_rt_lang.c`. Call `mui_rt_lang_keyword_count()` and
`mui_rt_lang_keyword()`, and the matching functions for functions, methods, and
events. The test `rt_lang` checks that the compiler knows every name in the
table. Set `MUI_RT_LANG` to 0 to leave the table out. A firmware doesn't link
the table unless it calls it.
