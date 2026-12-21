# Runtime

The runtime turns a screen into a live widget tree. The screen is the
application: you write it as markup, compile it on your computer, and load it at
run time, the widgets appear, and your code or a
script reacts to events. It sits on top of the core library (see the [glossary](PORTING.md#glossary) for terms such as band and main context), and it is for
products that have the memory for it.

The core stays small. A firmware that doesn't link the runtime pays nothing for
it.

## Where to read next

- [Script language reference](RUNTIME_LANGUAGE.md): keywords, functions, methods, and events.
- [Tags and attributes reference](RUNTIME_TAGS.md): every tag and attribute, layout, tab views, dialogs, and the table that tools read.
- [Script examples](RUNTIME_EXAMPLES.md): short documents that show how to use the script, from a label and a button to timers, bindings, and `persist`.
- [Choose what the firmware includes](RUNTIME_TARGET.md): every tag and switch with its dependencies and flash cost, and the errors when a document needs one that you left out.
- [Size breakdown](RUNTIME_SIZE_BREAKDOWN.md): what the runtime costs on a Cortex-M0+, by layer, file, symbol, and switch, and how to measure it again.
- [Study: a smaller screen loader](LOADER_STUDY.md): why the board loads screens that the compiler resolved, and what each step saved.
- [The subset for a static export](RUNTIME_EXPORT.md): what the C export of Studio supports.

## Write a document

```html
<mui>
  <panel id="card" x="10" y="10" w="50%" h="80" bg="#223344" radius="6">
    <label id="title" x="4" y="4" color="white">Hello</label>
    <button id="ok" x="4" y="30" onclick="on_ok">OK</button>
    <checkbox x="4" y="56" text="Remember" checked/>
  </panel>
  <slider id="vol" x="10" y="96" w="100" h="16" min="0" max="10" value="4"/>
</mui>
```

An element is a widget. Text inside a `label` or `button` is its text, with
white space reduced to single spaces. Every element accepts these attributes:

| Attribute | Meaning |
|---|---|
| `id` | A name for `mui_rt_find()`. |
| `x`, `y`, `w`, `h` | Position and size, relative to the parent. A number, or a percentage of the parent, such as `50%`. |
| `hidden`, `disabled` | Booleans. A bare attribute means true. |
| `opacity` | 0 to 255. |
| `font` | The name of a font in the bundle, or one that your resolver knows. |
| `bg`, `color` | Background and text color, as `#rgb`, `#rrggbb`, or a name such as `red`. |
| `radius`, `border`, `border-color`, `shadow` | Shape. They need `MUI_CFG_OBJ_STYLE`, and `MUI_CFG_BORDER` and `MUI_CFG_SHADOW` for the last two. |
| `onclick`, `onchange`, `onsubmit` | The name of a handler. |

The outer tag is `mui`, an invisible container that fills its parent. The others
are widgets, such as `panel`, `label`, and `slider`, and layout containers, such
as `row` and `grid`. Each tag has more attributes, such as `min` and `max` on a slider. The
[tags and attributes reference](RUNTIME_TAGS.md) lists them all. To add a tag of
your own, see [Add your own tag](#add-your-own-tag).

## Start the runtime

Fill in two structures. `mui_begin()` starts the library with the display and the
memory, and `mui_rt_begin()` opens a [bundle](SCREEN_BUNDLE_DESIGN.md), starts its
scripts, and loads the first page:

```c
#include <mui/mui_rt.h>
#include "app_bundle.h"             /* your screens, scripts, fonts, and images */

static uint32_t screen_ram[2048], script_ram[256];
static uint8_t bands[MUI_BAND_BYTES(240, 16)];

int main(void)
{
    const mui_config_t config = {
        .width = 240, .height = 320, .flush = lcd_flush,
        .memory.screen = MUI_MEM(screen_ram),
        .memory.bands = MUI_MEM(bands),
    };
    const mui_rt_app_t app = {
        .bundle = app_bundle, .start = "home",
        .script = MUI_MEM(script_ram),
        .log = uart_puts,
    };
    if (!mui_begin(&config) || !mui_rt_begin(&app)) for (;;) { }
    for (;;) {
        mui_tick(ms_since_last_call());     /* animations, timers, scripts, and page changes */
        mui_refresh();
    }
}
```

If `mui_rt_begin()` returns false, the log says why: the bundle is damaged, a
`board` function is missing, or the first page doesn't load. You can call it again,
for example after an update of the bundle. It ends what ran before.
`mui_deinit()` and the next `mui_begin()` end the runtime too.

For a bundle in external storage, give `mui_begin()` the `storage` driver, open the
bundle with `mui_bundle_open()`, and set `opened` in place of `bundle`.

`mui_rt.h` has the calls that `mui_rt_begin()` makes for you, such as
`mui_rt_set_bundle()` and `mui_rt_navigate()`. Use them if your program starts in
another order.

## Choose what to link

Every widget in your build has its tag, so there is no list to register. To make
the firmware smaller, turn off the widgets and features that your screens don't
use. Define their switches as 0, for example `-DMUI_USE_CHART=0`. A switch that needs
one that is off turns off too.

Build with `-ffunction-sections -fdata-sections` and link with `--gc-sections`,
or use link-time optimization. [Choose what the firmware includes](RUNTIME_TARGET.md)
lists every switch, with what each costs. A screen that needs one that you left out
fails to load with `MUI_RT_E_FEATURE`, or with `MUI_RT_E_TAG` for a widget.

## Load a screen

A device loads only compiled screens. Compile each one on your computer, with
the `mui_screen` tool or `mui_bundle_compile_screen()`:

```powershell
mui_screen home.screen home.h home_screen
```

To refuse at compile time what your firmware leaves out, give the tool the
firmware's switches and limits, for example `--preset Standard`. See
[Check screens and scripts against a firmware](RUNTIME_TARGET.md#check-screens-and-scripts-against-a-firmware).

Then load the array, or the same bytes in external storage:

```c
#include "home.h"

const mui_asset_t asset = MUI_ASSET_MEM(home_screen);
mui_rt_doc_t *doc = mui_rt_load_screen(mui_screen(), &asset, sizeof home_screen, &error);
```

A failed load returns NULL, removes everything it built, and fills in `error`
with the problem and where it is: a tag whose widget is off is `#` and its
number, for example `#2` for `<label>`. The compiler finds the rest on your
computer and reports the line: bad markup, an element that it doesn't know, and
a value that can't work, such as a slider whose `max` isn't above `min`. A
screen that the board loads has no attribute names and no text to parse. Call `mui_rt_unload()` to remove a
document, for example to show the next page. To keep several screens with their
scripts and assets in one image, use a
[bundle](SCREEN_BUNDLE_DESIGN.md).

## Handle events

Register a table of handlers, and an `onclick="on_ok"` attribute calls the
matching entry:

```c
static void on_ok(mui_obj_t *obj, mui_event_t event, void *user) { /* ... */ }
static const mui_rt_handler_entry_t handlers[] = { { "on_ok", on_ok } };
mui_rt_set_handlers(handlers, 1);
```

With `mui_rt_begin()`, set `handlers` and `handler_count` instead. With scripts, a
handler that the script defines comes first, and the table gets the names that the
script lacks.

For something more dynamic, such as a script engine, call
`mui_rt_set_dispatch()`. The runtime then passes you the handler name and the
object for every event, and you decide what to run.

## Resources

Documents refer to fonts and images by name. The runtime finds them in the
bundle, in internal memory or in external storage. A document whose font or image
isn't there fails to load with `MUI_RT_E_RESOURCE`, and `error.tag` has the name.

To supply them from somewhere else, set a resolver. The runtime asks it first:

```c
static const void *resolve(char kind, const char *name, void *user) { /* ... */ }
mui_rt_set_resolver(resolve, NULL);
```

`kind` is `'f'` for a font or `'i'` for an image. Return a `mui_font_t` or a
`mui_image_t`, or NULL to look in the bundle.

## Memory

The memory that depends on your screens and scripts comes from you, in the two
structures of [Start the runtime](#start-the-runtime). For each purpose, give a
buffer, or leave it out and give `alloc` and `free`:

| Purpose | Where you set it | What it holds |
| --- | --- | --- |
| Screen | `memory.screen` of `mui_config_t` | The widgets, element records, and template copies of the page that is shown |
| Bands | `memory.bands` | The lines being drawn |
| Image rows | `memory.images` | The rows of a compressed or scaled image while it draws |
| Storage | `memory.storage` | What is read ahead from external storage |
| Scripts | `script` of `mui_rt_app_t` | The variables and the stack of the scripts |

You can mix the two, for example fixed bands with screens from the heap of your
RTOS. With no `alloc`, the library allocates nothing, and the firmware links no
allocator.

A screen that runs out of memory fails to load with `MUI_RT_E_MEMORY`, and gives
back everything that it took. Then the page before it comes back.

**Size the screen** for your largest page, with the template copies that its
scripts make. Pages swap one at a time, so the memory never holds two. After your
largest page loads, `mui_mem_peak()` gives the most that the screen held.

**Size the scripts** with `mui_rt_sc_memory_size()`, or leave `script` out to
allocate exactly that. The compiler finds the deepest stack that the scripts can
reach and stores it in the bundle. It can't know the size of an array such as
`int v[n]`, or of an array that the firmware passes with an event. A bundle with one
of these gets 256 bytes more, or `script_extra` if you set it. If your buffer is
smaller than what the scripts can need, the log says how many bytes they need.

Everything else is a fixed array, sized by its macro: the timers, the
animations, the page history, the script engine's state, and the caches.
[The limits](RUNTIME_TARGET.md#read-the-tables) list each with its RAM, so a
small board can shrink them.

A load reads a screen where it is. From memory that the processor maps, such as
internal flash, it reads the operations in place and copies nothing. From
external storage, it reads each operation through a window of `MUI_RT_WINDOW`
bytes (288) on the stack, and copies a list's rows straight into the element's
memory. A load takes about `MUI_RT_WINDOW` + 12 &times; `MUI_RT_DEPTH_MAX` + 64
bytes of stack, about 550 B, and frees it when it ends. A screen that nests
deeper than `MUI_RT_DEPTH_MAX` (16) fails with `MUI_RT_E_MEMORY` and the tag
`depth`. The compiler puts every string of an operation in its first 288 bytes,
and refuses an element whose strings are longer.

A tag whose widget keeps a pointer to its text, such as `checkbox`, must copy
the text with `mui_rt_keep()`, because the window moves on. The copy lives as
long as the document. A tag of your own that reads many bytes, such as a table,
can copy them with `mui_rt_bytes()`.

## Style a document

A `<style>` element holds rules that set the style attributes of many
elements at once:

```html
<mui>
  <style>
    button { radius: 4; border: 1 }
    .primary, .danger { radius: 9 }
    .danger { bg: red }
  </style>
  <button class="primary">Save</button>
  <button class="danger" radius="12">Delete</button>
</mui>
```

A selector is a tag name or `.class`, and an element can have several
classes. Put the `<style>` element before the elements that use it. An
attribute on the element beats a class rule, a class rule beats a tag rule, and
a later rule beats an earlier one. A rule that the parser can't read is skipped.
The compiler applies the rules on your computer, so the board gets each
element's own values and has no code for rules or classes. A screen with rules
needs only what the values need, such as `MUI_RT_STYLE_ATTRS`.

### Clicks and touches

A click goes to the element that you tap, and then to each parent that has an
`onclick`. So one handler on a `column` hears the taps on everything inside it.
A `dialog` keeps the clicks of its children. `goto` and `back` stop the click,
so the innermost one wins. In a `muis` handler, `event_source()` returns the
element where the click started, and `event_stop()` ends it. See
`MUI_CFG_CLICK_UP`.

Elements that only show something, such as a label or a progress bar, let a
touch reach what is under them, unless they have a handler. `touch="block"` or
`touch="pass"` overrides that for one element, and `touch="auto"` is the
default. See `MUI_CFG_TOUCH_THROUGH`.

### Lists and scroll views

`<listbox items="One|Two|Three" selected="0" onchange="picked"/>` shows rows
that the user scrolls and picks. `|` separates the items, up to
`MUI_RT_ITEMS_MAX`. A script reads and writes `selected`, where -1 means none.

`<scrollview>` holds elements that the user drags. Place them with `x` and `y`,
or put a `row` or a `column` inside.

`<combobox>` and `<roller>` take the same `items` and `selected`.

### Other controls

| Element | Attributes | Script member |
|---|---|---|
| `radio` | `text`, `group` (a number), `checked` | `checked`. Writing 0 does nothing. |
| `arc` | `min`, `max`, `value`, `width`, `readonly` | `value` |
| `textarea` | `capacity`, `text` | None. Read the text from C with `mui_textarea_text()`. |
| `spinner` | `period`, in milliseconds | None |
| `scrollbar` | `total`, `page`, `value`, `for` | `value` |
| `tooltip` | `for`, `text`, `delay` in milliseconds | None |
| `chart` | `values`, `colors`, `type` (`line` or `bar`), `points`, `min`, `max`, `grid` | None. A script calls `push()`, `set_point()`, and `point()`, and C calls `mui_chart_push()`. |

`for` names the `id` of an element that has the same parent and comes before
this one. A scroll bar takes a `scrollview` there, and the two then follow each
other. In a chart, `,` separates values and `|` separates series, for example
`values="1,2,3|4,5,6"`.

If your documents don't use a control, turn off its switch, such as
`MUI_USE_LISTBOX=0`, and the firmware doesn't link the widget.

### Themes

`<mui theme="mui-dark">` sets the style of the whole display when the document
loads. The names are `light`, `dark`, `mono`, `mui-light`, and `mui-dark`, as in
`mui_style_light()` and its siblings. A document with no `theme`, or with a name
that the runtime doesn't know, keeps the current style. So a theme stays when
you go to a page that doesn't name one. It works for a single compiled screen
and for a bundle.

`MUI_RT_THEME=0` leaves it out. The documents still load.

## Script a document

A document can carry its own code, the way a web page carries JavaScript. Put
it in a `<script>` element. Use a CDATA section, so that `<` and `&` in the
code need no escapes:

```html
<mui>
  <label id="title" x="10" y="10">Hello</label>
  <button id="ok" x="10" y="40" onclick="on_ok">OK</button>
  <script type="muis"><![CDATA[
    static int count = 0;
    void on_ok(button *self) {
      char text[24];
      count += 1;
      format(text, "Clicked %d", count);
      title->text = text;
    }
  ]]></script>
</mui>
```

The only script language is `muis`. A `<script>` with no `type`, or with
`type="tinyscript"`, fails the build. A tool on your computer compiles the
scripts of all screens into one image, which goes into the bundle. The device
never reads script text.

The language is in [Script language reference](RUNTIME_LANGUAGE.md).

### Build the engine

The engine is part of the runtime: compile `src/*.c`, `src/widgets/*.c`, and
`rt/src/*.c`, with `include` and `rt/include` on the include path. With CMake, call
`mui_add_rt()`. The compilers in `rt/sc` and `rt/tools` run on your computer, so
leave them out of the firmware.

`mui_rt_begin()` starts the scripts of the bundle. To give them `board` functions
and storage for `persist` variables, set `boards`, `board_count`, `load`, and `save`
in `mui_rt_app_t`.

Scripts and handlers run in the main context, the one place that calls the
library, when it calls `mui_rt_begin()`, `mui_tick()`, or the input functions.
Don't call into the engine from an interrupt. To raise events, pass
`mui_rt_sc_vm()` to the functions of your board file: see
`rt/include/mui/mui_rt_sc.h`.

To build without scripts, define `MUI_USE_SCRIPTS=0`.

### Build without float

If your scripts use no `float`, define `MUI_USE_FLOAT=0`. On a Cortex-M0+, this saves about 5 kB of flash, because nothing
else in the firmware needs the floating-point routines.

Tell the compiler too, so that a script with a `float` fails on your computer and
not on the device:

- In your own tool, set `no_float` in `mui_sc_input_t`.
- With the export tool, put `--no-float` first: `mui_sc_export --no-float outdir ...`.

C that the export writes for a script without `float` has no floating-point code.

The image records that it needs `float`. A VM without it refuses such an image:
`mui_rt_sc_start()` returns `MUI_SC_E_FLOAT`.

### Leave out parts of the language

Three groups of the language are switches. All default to 1. Define one as 0, and
the firmware leaves the code out:

| Switch | What it leaves out | Flash saved |
| --- | --- | --- |
| `MUI_USE_STRINGS` | `print`, `format`, `parse_int()`, `strlen()`, `strcmp()`, `strcpy()`, `strcat()` | about 1.7 kB |
| `MUI_USE_TEMPLATES` | `template()`, copies of a template, and their parts | about 1 kB |
| `MUI_USE_ASSETS` | `asset()` and the functions that read one | about 0.6 kB |

Like `float`, the image records what it needs. A firmware that lacks a group
refuses such an image: `mui_rt_sc_start()` returns `MUI_SC_E_FEATURE` and logs
the switch. Tell the compiler too, with the `without` field of `mui_sc_input_t`,
so that the first use is an error on your computer. [Choose what the firmware
includes](RUNTIME_TARGET.md) lists the numbers for every switch.

### Use link-time optimization

Compile every file with `-flto` and link with `-flto`, both with the same
optimization level. On a Cortex-M0+ with `-Os`, this saves about 5 kB of flash
and loses no feature. With CMake, set `CMAKE_INTERPROCEDURAL_OPTIMIZATION` to
`ON`. The tests build and run the examples this way on the host, and build a
Cortex-M0+ firmware. They don't run that firmware on a device, so check yours on
your board.

Keep interrupt handlers and anything else that only hardware calls marked as used,
as your vendor's startup code usually does: the optimizer removes what nothing in
the program calls.

### Add and remove elements

To add elements while the program runs, design a template: a screen with one
element, which can be anything, such as a popup, a card, or a single button. You
give it a name, and a script makes copies of it. A device never reads markup.

```c
void ask(button *self) {
  Popup *p = template("Popup");     // in the current screen, where it was designed
  p->x = 20;
  p->title->text = "Stop the pump?";
}
void add_row(button *self) {
  Row *r = template("Row", sidebar);  // inside the element `sidebar`
}
void delete_row(button *self) { Row.remove(); }  // in the script of the template Row
```

A script can make any number of copies, move them, and remove them. Each copy
has its own part names, so `p->title` is the `title` of that copy. A template
can have a script of its own, which holds functions only, and there the
template's name means the copy where the event started. A script can't move a
copy to another parent, and inside a row, a column, or a grid, the layout sets
the position.

A bundle carries its templates. A firmware without a bundle gives the compiled
templates to `mui_rt_set_templates()`. From C, call `mui_rt_add()`,
`mui_rt_part()`, and `mui_rt_remove_obj()`. A template can't contain `<style>`. Put its styles in
attributes.

What an element needs for its style, handlers and text stays with its document
until you unload it, so a page that adds and removes elements all day grows
by a few dozen bytes each time. Reuse elements where you can, and use `hidden`
for rows that come and go.

### Pages

An app is usually several pages. Give the runtime a function that returns the
compiled screen for a page name, and then ask for pages by name:

```c
static const void *pages(const char *name, size_t *len, void *user)
{
    if (!strcmp(name, "home"))     { *len = sizeof home_screen;     return home_screen; }
    if (!strcmp(name, "settings")) { *len = sizeof settings_screen; return settings_screen; }
    return NULL;
}

mui_rt_set_pages(pages, NULL);
mui_rt_navigate("home");
for (;;) { mui_tick(ms); mui_refresh(); }
```

```c
void open_settings(button *self) { navigate("settings"); }
void close(button *self) { back(); }
```

For a button that only changes the page, skip the script: write
`<button goto="settings">` or `<button back>`.

`navigate()` and `back()` take effect in the next `mui_tick()`, so a handler
can call them on its own page. The old page unloads and its timers stop, and
then the new page loads, so the memory holds one page at a time. The last
`MUI_RT_NAV_DEPTH` pages stay on the back stack. If the new page fails to
load, the old page loads again, and the error goes to the log. A screen's
variables that aren't `static` or `persist` start again each time it loads.
Turn pages off with `MUI_USE_PAGES=0`.

### Timers, board functions, and the log

A timer names the function that it calls. Timers run in `mui_tick()`, which you
call once per loop with the milliseconds since the last call. The same call
applies page changes. A page change stops the timers.

**How often to call `mui_tick()`.** A timer fires at most once per call, and
it doesn't catch up. When a timer fires, its wait starts again at the full
period, and the time that passed beyond the period is lost. Call `mui_tick()`
at least twice as often as your shortest timer period, and more often if you
need the time to be exact.

For example, a script calls `every(1000, tick)`, and the loop calls
`mui_tick(2500)` because a slow redraw delayed it:

- The timer fires once, not twice. It misses one period.
- The next wait is 1,000 ms from that call. The 500 ms beyond the second period
  is lost, so a counter of seconds runs slow.

If your loop can run slowly, don't count time by counting timer calls. Read a
clock in C, and give the value to the script through a `board` function.

A `board` function is a C function that a script calls, and an `event` is a
function that your firmware raises in the script. See
[The board interface](SCRIPT_LANGUAGE_DESIGN.md#the-board-interface).

```c
board void backlight(int percent);

void on_dim(button *self) { backlight(20); }
```

```c
mui_rt_set_log(uart_puts);              /* Optional. Script errors and print() go here. */
```

Turn the timers off with `MUI_USE_TIMERS=0`.

### Add another engine

To use a different language, fill in a `mui_rt_script_engine_t` with `unload`,
`call` (for timers), `reset` (for pages), `tick`, and `stop` (for `mui_rt_end()`),
register it with
`mui_rt_set_script_engine()`, and call `mui_rt_set_dispatch()` to receive
events. The runtime never gives the engine script text: the bundle holds the
compiled scripts, and the engine starts a page's script when the page shows. The functions `mui_rt_find_any()`,
`mui_rt_id()`, and `mui_rt_prop_get()` and its siblings give your binding access
to the elements without knowing the widgets.

## Add your own tag

A tag has two halves: a `mui_rt_tag_t` on the board, and an entry for the
compiler on your computer. Give the tag a number from 128 to 254, and list its
arguments in the order that `create` reads them:

```c
/* On the board */
static mui_obj_t *create_gauge(mui_obj_t *parent, mui_rt_args_t *args)
{
    int16_t value = mui_rt_i16(args);
    const char *caption = mui_rt_str(args);   /* valid during the call */
    return my_gauge_create(parent, value, caption);
}
const mui_rt_tag_t tag_gauge = { 130, create_gauge, NULL, NULL, NULL };

/* On your computer, before mui_bundle_compile_screen() */
static const mui_bundle_tag_t own[] = { { "gauge", 130, "value:i caption:s", false } };
mui_bundle_set_tags(own, 1);
```

Give `mui_rt_begin()` a list of your own tags in `tags` and `tag_count`, or call
`mui_rt_register()`. The built-in tags stay. The compiler writes the attributes
that the list names, and the attributes that every element has, such as `x`,
`id`, and `bg`. A read past the arguments gives 0, or an empty string, so a
`create` that reads one too many gets a default and never reads outside the
data. A string is valid until the tag reads past the strings of its element:
from external storage, a later read can move the window. Use the strings, or
copy them with `mui_rt_keep()`, before you read the numbers after them. Studio needs the same entry to compile your screens. If you change the list,
compile the screens again.

## Compiled screens

A compiled screen is a list of operations that the compiler resolved from the
markup: tag numbers, numbers, colors, and each element's own style. The board
needs no text parser and no attribute names to load it. For the format and the functions that
go with it, see
[Compiled screens, the bundle, and script scopes](SCREEN_BUNDLE_DESIGN.md#the-compiled-screen).

## Data assets

A data asset is a file of your project, such as a calibration table or a text,
that scripts and C code read by name. The runtime doesn't interpret its bytes.

In a bundle, add each file as a `MUI_BUNDLE_DATA` entry in the
`MUI_SECTION_DATA` section. You can put that section in external storage and
leave the rest in internal memory. Without a bundle, give a list:

```c
static const mui_rt_asset_entry_t files[] = { { "cal", MUI_ASSET_MEM(cal), 64 } };
mui_rt_assets_list(files, 1);
```

A script of the `muis` language reads an asset through a handle:

| Call | Result |
|---|---|
| `asset("name")` | The handle, or 0 if there is no such asset. The name is in quotes. |
| `asset_size(h)` | The size in bytes, or -1 for a bad handle |
| `asset_read(h, offset, to)` | Fills a variable, a struct, or an array. Returns the number of whole values or structs that it read. |
| `asset_text(h, offset, text)` | Fills a `char` array and ends it with a zero. Returns the number of bytes. |
| `asset_u8`, `asset_i8`, `asset_u16`, `asset_i16`, `asset_i32` | The number at an offset, or 0 if it isn't all inside the asset |

A read never stops a script. Past the end, at a negative offset, or with a bad
handle, `asset_read()` returns 0 and leaves the rest of its target as it was.
Numbers are little-endian. A struct takes the bytes as they are, so lay out the
file as the script lays out the struct: each field starts on a multiple of its
size, which is 1 byte for `char` and `bool`, and 4 bytes for `int` and `float`.

A read blocks until the data arrives, also from external storage, so read large
files in parts. If storage fails or times out, the bytes are zero, and the
library reports the error as it does for an image.

```c
static int gain[8];
void load() {
    int h = asset("cal");
    if (asset_read(h, 0, gain) < len(gain)) status->text = "no calibration";
}
```

In C, `mui_rt_asset()` gives the handle of a name, and `mui_rt_asset_at()` says
where the asset is, to read with `mui_asset_read()`. A script can pass a handle
to a `board` function. `mui_rt_asset_verify()` checks a whole asset against its
CRC. The declarations are in `mui/mui_rt_assets.h`. To leave
the calls out, define `MUI_USE_ASSETS=0`.

In the plain C export, you write `muis_asset_find()`, `muis_asset_size()`, and
`muis_asset_read()`, which `muis_scripts.h` declares.

The plain C export also lets you place each screen's script. Every function and
text of `muis_scripts.c` carries `MUIS_CODE(n)` or `MUIS_DATA(n)`, where `n` is
the screen's number, and 0 is the root script. Both are empty unless you define
them before the file, for example:

```c
#define MUIS_CODE(screen) __attribute__((section(".muis_code." #screen), noinline))
#define MUIS_DATA(screen) __attribute__((section(".muis_data." #screen)))
```

## Run the demo

`examples/runtime` has two pages, `home.screen` and `settings.screen`, that use
styles, rows, columns, a grid, timers, added and removed elements, `board`
functions, and navigation. The demo compiles them on your computer and serves them. Build
`mui_rt_demo`, and run it:

```sh
cmake -S . -B out/build/demo -G Ninja -DSDL_SHARED=OFF -DSDL_STATIC=ON
cmake --build out/build/demo --target mui_rt_demo
out/build/demo/sim/mui_rt_demo
```

Edit a page and run the demo again to see the change. `--pages <folder>` serves
your own pages, and `--shot file.bmp --click x,y` runs without a window, taps,
and saves the screen.

## Limits

- The compiler reads a small markup language: no DTDs and no namespaces. Its buffers
  have fixed sizes that you set with `MUI_XML_BUF_MAX`, `MUI_XML_ATTR_MAX`,
  `MUI_XML_DEPTH_MAX`, and `MUI_XML_TEXT_MAX`.
- A load reads a screen from external storage through a window of
  `MUI_RT_WINDOW` bytes, and elements nest at most `MUI_RT_DEPTH_MAX` deep.
  The strings of one element fit in 288 bytes.
- The tests include a mutation fuzzer that loads thousands of damaged
  documents under the sanitizers.
- Scripts run in the main context, and timers run from `mui_tick()`. The
  runtime starts no threads.
