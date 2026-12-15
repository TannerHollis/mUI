# Runtime

The runtime turns an XML document into a live widget tree. The document is the
application: you load it at run time, the widgets appear, and your code or a
script reacts to events. It sits on top of the core library, and it is for
products that have the memory for it.

The core stays small. A firmware that doesn't link the runtime pays nothing for
it.

## Write a document

```xml
<mgui>
  <panel id="card" x="10" y="10" w="50%" h="80" bg="#223344" radius="6">
    <label id="title" x="4" y="4" color="white">Hello</label>
    <button id="ok" x="4" y="30" onclick="on_ok">OK</button>
    <checkbox x="4" y="56" text="Remember" checked/>
  </panel>
  <slider id="vol" x="10" y="96" w="100" h="16" min="0" max="10" value="4"/>
</mgui>
```

An element is a widget. Text inside a `label` or `button` is its text, with
white space reduced to single spaces. Every element accepts these attributes:

| Attribute | Meaning |
|---|---|
| `id` | A name for `mg_rt_find()`. |
| `x`, `y`, `w`, `h` | Position and size, relative to the parent. A number, or a percentage of the parent, such as `50%`. |
| `hidden`, `disabled` | Booleans. A bare attribute means true. |
| `opacity` | 0 to 255. |
| `font` | A font name, which your resolver turns into a font. |
| `bg`, `color` | Background and text color, as `#rgb`, `#rrggbb`, or a name such as `red`. |
| `radius`, `border`, `border-color`, `shadow` | Shape. They need `MG_CFG_OBJ_STYLE`, and `MG_CFG_BORDER` and `MG_CFG_SHADOW` for the last two. |
| `onclick`, `onchange`, `onsubmit` | The name of a handler. |

The tags are `mgui` (an invisible container that fills its parent), `panel`,
`label`, `button`, `checkbox`, `toggle`, `slider`, `progress`, `separator`,
`textfield`, `image`, `tabview`, `tab`, `keyboard`, and `dialog`. Each tag has more attributes, such as `min` and `max`
on a slider. Add your own tags by filling in a `mg_rt_tag_t`.

## Choose what to link

You decide which tags a document may use. Each tag is a separate `const` object
that the linker keeps only if you reference it:

```c
static const mg_rt_tag_t *const tags[] = {
    &mg_rt_tag_mgui, &mg_rt_tag_label, &mg_rt_tag_button,
};
mg_rt_register(tags, 3);
```

Build with `-ffunction-sections -fdata-sections` and link with `--gc-sections`,
or use link-time optimization. A product that serves only labels and buttons
then carries only those widgets and only that part of the runtime. On a
Cortex-M0+ with GCC 13 and `-Os`, a firmware that registers `mgui`, `label`, and
`button` links to 19.5 KB of code, with the core, parser, and loader included.
Registering all ten standard tags takes it to 23.9 KB. Features
such as ids, handlers, style attributes, and percentages have switches in
`mg_rt.h`: `MG_RT_IDS`, `MG_RT_HANDLERS`, `MG_RT_STYLE_ATTRS`, and
`MG_RT_PERCENT`.

## Load a document

Three ways, with the same result:

```c
/* From memory. */
mg_rt_doc_t *doc = mg_rt_load(mg_screen(), xml, length, &error);

/* As it arrives, in chunks of any size. Widgets appear as their elements do. */
mg_rt_load_t *load = mg_rt_begin(mg_screen());
mg_rt_feed(load, chunk, chunk_length);
mg_rt_doc_t *doc = mg_rt_end(load, &error);

/* From an asset in flash or external storage. */
mg_rt_doc_t *doc = mg_rt_load_asset(mg_screen(), &asset, size, &error);
```

A failed load returns NULL, removes everything it built, and fills in `error`
with the problem, the line, and the element. Call `mg_rt_unload()` to remove a
document, for example to show the next page.

## Handle events

Register a table of handlers, and an `onclick="on_ok"` attribute calls the
matching entry:

```c
static void on_ok(mg_obj_t *obj, mg_event_t event, void *user) { /* ... */ }
static const mg_rt_handler_entry_t handlers[] = { { "on_ok", on_ok } };
mg_rt_set_handlers(handlers, 1);
```

For something more dynamic, such as a script engine, call
`mg_rt_set_dispatch()`. The runtime then passes you the handler name and the
object for every event, and you decide what to run.

## Resources

Documents refer to fonts and images by name. You supply them with a resolver:

```c
static const void *resolve(char kind, const char *name, void *user) { /* ... */ }
mg_rt_set_resolver(resolve, NULL);
```

`kind` is `'f'` for a font or `'i'` for an image. Return a `mg_font_t` or a
`mg_image_t`, or NULL.

## Memory

The runtime uses the allocator that you gave the core. Loading needs about 1 KB
for the parser, which the runtime frees when the load ends. A tag whose widget
keeps a pointer to its text, such as `checkbox`, must copy the text with
`mg_rt_keep()`. The copy lives as long as the document.

## Style a document

A `<style>` element holds rules that set the style attributes of many
elements at once:

```xml
<mgui>
  <style>
    button { radius: 4; border: 1 }
    .primary, .danger { radius: 9 }
    .danger { bg: red }
  </style>
  <button class="primary">Save</button>
  <button class="danger" radius="12">Delete</button>
</mgui>
```

A selector is a tag name or `.class`, and an element can have several
classes. Put the `<style>` element before the elements that use it. An
attribute on the element beats a class rule, a class rule beats a tag rule, and
a later rule beats an earlier one. A rule that the parser can't read is skipped.
Turn the feature off with `MG_RT_CLASSES`.

## Script a document

A document can carry its own code, the way a web page carries JavaScript. Put
it in a `<script>` element. Use a CDATA section, so that `<` and `&` in the
code need no escapes:

```xml
<mgui>
  <label id="title" x="10" y="10">Hello</label>
  <button id="ok" x="10" y="40" onclick="on_ok">OK</button>
  <script type="tinyscript"><![CDATA[
    var count = 0
    func on_ok(who, event) {
      count = count + 1
      begin()
      print "Clicked ", count
      title.text = text()
    }
  ]]></script>
</mgui>
```

The runtime collects the scripts while it parses and runs them in order after
the whole document has loaded, so a script can use any element, wherever it
sits. A script that fails doesn't stop the others or the document. The load
still succeeds, and `error.status` is `MG_RT_E_SCRIPT`.

The runtime doesn't know any language itself. It hands each script to a script
engine that you register with `mg_rt_set_script_engine()`. The library provides
one, a fork of [TinyScript](https://github.com/totalspectrum/tinyscript) that
lives in `rt/ts` and changes whatever mgui needs. It is MIT licensed, and the
upstream notice stays in the source.

A firmware with the runtime, two tags, and the engine links to about 41 KB of
flash and 5 KB of RAM on a Cortex-M0+. The engine keeps all of its data in one
block of memory that you give it. 2 KB runs small pages.

### The language

Variables hold integers. A string literal, in double quotes or in braces, is a
value that you pass to a function. Braces nest and can hold quotes, so they suit
XML:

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

### Methods, templates, bindings, handlers, and the store

An element has methods, and `add` builds new elements from a template. In a
template, `$1` to `$9` stand for the arguments, and `$$` is a dollar sign:

```
var row = {<button id="r$1" class="danger" onclick="on_del">Delete item $1</button>}
func on_add(who, event) {
  n = n + 1
  items.add(row, n)
}
func on_del(who, event) { who.remove() }
```

| Method | Does |
|---|---|
| `show()`, `hide()` | Sets `hidden` to 0 or 1. |
| `enable()`, `disable()` | Sets `enabled` to 1 or 0. |
| `remove()` | Deletes the element and everything under it. |
| `clear()` | Deletes everything under the element. |
| `add(template, a, b, c)` | Adds the elements of the filled-in template. Returns 1, or 0 if the XML is wrong. |
| `animate("property", to, ms, ease)` | Animates `x`, `y`, `w`, `h`, or `opacity`. `ease` is optional: `"linear"`, `"in"`, `"out"`, `"inout"`, `"overshoot"`, or `"bounce"`. |

A **binding** says that a member follows an expression. You write it once, and
the engine keeps it true:

```
bind progress.value = slider.value
bind clock.text = label.text
bind panel.w = slider.value * 2 + 20
```

Every `MG_RT_TS_BIND_MS` (50 ms by default), the engine evaluates each
expression and writes the result to the member if it changed. A binding sees the
global variables and the elements, and not the locals of a function. A binding
that fails, or whose element is gone, is dropped, and the log says so. Up to
`MG_RT_TS_BINDS` (8) can be live. A page change drops them all.

An **`on` handler** attaches code to an element without an `onclick` attribute.
The events are `click`, `change`, and `submit`. The body is a function with the
parameters `who` and `event`:

```
on toggle.change { panel.hidden = 1 - toggle.checked }
```

It replaces the handler that the element's attribute names for that event. Each
`on` takes a few dozen bytes until the page unloads.

The **store** keeps numbers that outlive a page. A page change throws away every
script variable, so keep settings here:

```
store.volume = 30
slider.value = store.get("volume", 50)     # 50 if there is no volume yet
```

You provide the storage with `mg_rt_ts_set_store()`: a table in RAM, or flash.
A key that isn't there reads as 0. The store holds numbers only. Without a
store, the name `store` doesn't exist.

#### Leave out what you don't use

Each feature has a switch. A firmware that doesn't use a feature turns it off,
and the code goes away. The sizes are for a Cortex-M0+, with the runtime and two
tags:

| Switch | Turns off | Flash it saves |
|---|---|---|
| `TS_METHODS=0` | Methods and templates | about 1 KB |
| `TS_BIND=0` | `bind` | about 0.6 KB |
| `TS_ON=0` | `on` | about 0.5 KB |
| `MG_RT_TS_STORE=0` | `store` | about 0.3 KB |

With every switch off, the firmware is 40.9 KB of flash and 4.8 KB of RAM. With
every switch on, it is 43.3 KB and 5.0 KB. `rt_ts` tests the features, and
`size_ts_m0` and `size_ts_lean_m0` check both sizes.

### The script functions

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
| `animate(element, "property", to, ms)` | Animates `"x"`, `"y"`, `"w"`, `"h"`, or `"opacity"`. |
| `append("parentId", xml)` | Adds the elements of an XML fragment to an element. An empty `parentId` means the root of the newest page. |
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
a script or a handler is reported through `mg_rt_ts_last_error()` and the log,
and doesn't stop the program. Outside `begin()`, `print` writes to the log.

### Build the engine

The engine builds by default. In your own build, compile `rt/ts/mg_rt_ts.c` and
`rt/ts/tinyscript.c`, and add `rt/include` to the include path. Pass
`-DMGUI_RT_TS=OFF` to CMake to leave it out. Then call `mg_rt_ts_init()` with a
block of memory, and register your tags as usual:

```c
static char memory[2048];
int main(void)
{
    /* ... mg_init(), mg_rt_register() ... */
    mg_rt_ts_init(memory, sizeof memory);
    mg_rt_load_asset(mg_screen(), &page, page_size, &error);
}
```

Scripts and handlers run on the thread that calls `mg_rt_load()`, `mg_rt_tick()`,
or the input functions. Don't call into the engine from an interrupt.
`rt/include/mgui/mg_rt_ts.h` is the reference for the C side.

### Add and remove elements

A script builds new elements from XML text, so every tag, attribute, class and
handler works in them:

```
func add_row(who, event) {
  begin()
  print {<button id="row}, n, {" onclick="pick">Row }, n, {</button>}
  append("list", text())
  n = n + 1
}
func drop(who, event) { remove(who) }
```

A fragment can't contain `<script>` or `<style>`. If any part of it fails, the
fragment adds nothing. From C, call `mg_rt_append()` and `mg_rt_remove()`.
You can call `remove()` from the element's own handler.

What an element needs for its style, handlers and text stays with its document
until you unload it, so a page that adds and removes elements all day grows
by a few dozen bytes each time. Reuse elements where you can, and use `hidden`
for rows that come and go.

### Pages

An app is usually several pages. Give the runtime a function that returns the
XML for a page name, and then ask for pages by name:

```c
static const char *pages(const char *name, size_t *len, void *user)
{
    if (!strcmp(name, "home"))     { *len = sizeof home_xml - 1;     return home_xml; }
    if (!strcmp(name, "settings")) { *len = sizeof settings_xml - 1; return settings_xml; }
    return NULL;
}

mg_rt_set_pages(pages, NULL);
mg_rt_navigate("home");
for (;;) { mg_tick(ms); mg_rt_tick(ms); mg_refresh(); }
```

```
func open_settings(who, event) { navigate("settings") }
func close(who, event) { back() }
```

For a button that only changes the page, skip the script: write
`<button goto="settings">` or `<button back>`.

`navigate()` and `back()` take effect in the next `mg_rt_tick()`, so a handler
can call them on its own page. The old page unloads and its timers stop. The
last `MG_RT_NAV_DEPTH` pages stay on the back stack. If the new page fails to
load, the old page comes back, and the error goes to the log. Every page starts
with a clean script state, so a page can declare the same variables as another one.
Keep state that must outlive a page in your C code, and read it with `call()`.
Turn pages off with `MG_RT_PAGES`.

### Timers, native functions, and the log

A timer names the function that it calls. Call
`mg_rt_tick()` once per loop with the milliseconds since the last call, next to
`mg_tick()`. This `mg_rt_tick()` is the same call that applies page changes. The runtime stops every timer when the last document unloads.

```c
static int32_t set_backlight(const char *level) { return backlight_set(atoi(level)); }
static const mg_rt_native_t native_backlight = { "backlight", set_backlight };
static const mg_rt_native_t *const natives[] = { &native_backlight };

mg_rt_set_natives(natives, 1);
mg_rt_set_log(uart_puts);               /* Optional. Script errors go here too. */
```

```
func blink() { set(led, "hidden", 1 - get(led, "hidden")) }
every(500, "blink")
call("backlight", 80)
```

Make each native a separate `const`, so the linker removes the ones that you
don't list. A native takes one string, and a number arrives as its text.
Turn the timers off with `MG_RT_TIMERS`.

### Add another engine

To use a different language, fill in a `mg_rt_script_engine_t` with `run` and
`unload`, `call` (for timers), and `reset` (for pages), register it with `mg_rt_set_script_engine()`, and call
`mg_rt_set_dispatch()` to receive events. The functions `mg_rt_find_any()`,
`mg_rt_id()`, and `mg_rt_prop_get()` and its siblings give your binding access
to the elements without knowing the widgets.

## Tabs, dialogs, and the keyboard

Three more tags need their widget, `MG_USE_TABVIEW`, `MG_USE_DIALOG`, or
`MG_USE_KEYBOARD`, and your firmware registers them with `mg_rt_register()`.

```xml
<tabview id="tabs" w="200" h="120" selected="1" onchange="on_tab">
  <tab title="Home"><label>Welcome</label></tab>
  <tab title="Settings"><toggle id="dark"/></tab>
</tabview>
<keyboard y="130"/>
<dialog id="ask" title="Save?" message="Keep your changes?" buttons="Cancel,Save" onchoice="on_pick"/>
```

- **`tabview` and `tab`.** A `tab` is a page, so the elements inside it are the
  content of the page. A `tab` works only inside a `tabview`, and its `title` is
  the text on the tab. The `selected` attribute on the `tabview` is the index of
  the tab that shows first, and it starts at 0. The `onchange` handler runs when
  the user picks a tab. A script reads and writes `tabs.selected`.
- **`keyboard`.** It has no attributes of its own, only the position and size
  that every element has. It sends its keys to the element that has the focus.
- **`dialog`.** The attributes are `title`, `message`, and `buttons`, which is a
  list separated by commas, such as `buttons="Cancel,Save"`. At most 6 buttons
  fit, and the default is `OK`. A dialog is a popup that deletes itself when the
  user answers, so a dialog is closed when the document loads. It opens when it
  has `open="true"`. A script opens one by adding it with
  `append("", "<dialog open=\"true\" .../>")`. The `onchoice` handler runs
  when the user answers. Inside it, `who.choice` is the number of the button,
  starting at 0, and -1 means that the user pressed Esc. A dialog belongs to the
  page that opened it, so it closes when that page unloads, for example when you
  navigate to another page.

To draw every dialog open, for example in a designer, call
`mg_rt_set_preview(true)` before `mg_rt_load()`.

## The table of tags and properties

`mg_rt_schema.h` lists every tag, attribute, script member, and event as a
plain C table. The runtime tests check the table against the widgets, so you
can trust it. A tool such as mgui Studio reads this table and doesn't keep its
own list. To use it, add `rt/include` to your include path and compile
`rt/src/mg_rt_schema.c`. Then call `mg_rt_schema_count()` and
`mg_rt_schema_at()`. A row with the tag `*` applies to every tag.

Each row has a `kind`:

- **Attribute.** An attribute in the document.
- **Member.** A member that a script reads and writes, as in `title.text`.
- **Event.** An attribute that names a handler, such as `onclick`.
- **Rule.** A property that a rule in a `<style>` element can set. These rows
  have the tag `style`. They are `bg`, `color`, `radius`, `border`,
  `border-color`, and `shadow`, which are the same style attributes that an
  element has. A selector is a tag name or a `.class`, and the `class`
  attribute on an element, a list of class names separated by spaces, picks the
  rules.

The row of a **per-child attribute** has a `parent`, a list of tags separated by
commas. The attribute applies only to a child of one of them. The attributes
`grow`, `margin`, and `self` apply to a child of `row` or `column`, and `row`,
`col`, `row-span`, `col-span`, and `cell` apply to a child of `grid`. A row
with no `parent` applies to a child of any tag. The container tags are `row`,
`column`, and `grid`. There is no separate `flex` tag, because `row` and
`column` are the flex containers. Their attributes are `gap`, `padding`,
`justify`, `align`, `wrap`, and `autosize`, and a `grid` has `rows`, `cols`, and
`gap`. The `style` and `script` elements are in the table too, because a tool
must not offer them as a widget.

A test reads the runtime's source and checks that every attribute it reads is in
the table, so the table can't fall behind the code. A member can
be read-only or write-only. A script reads a button's `text`, a progress
`value`, and `opacity` only if `MG_RT_PROPS_EXTRA` is 1, which is the default.
The lean size check sets it to 0.

## The table of the script language

`mg_rt_lang.h` describes the script language as plain C data: the keywords, the
built-in functions, the element methods, and the events. A tool reads it to
offer completion and help. Each function and method has parameter names and
kinds, how many parameters are required, a result kind, a one-line
description, and a flag for whether the static C export supports it. The
members of an element are in the table of tags and properties, the rows of kind
`MG_RT_SCHEMA_MEMBER`.

To use it, add `rt/include` to your include path and compile
`rt/src/mg_rt_lang.c`. Call `mg_rt_lang_keyword_count()` and
`mg_rt_lang_keyword()`, and the matching functions for functions, methods, and
events. A test in `test_rt_ts.c` reads the engine's source and checks that
every keyword, function, and method is in the table, and that the table has
nothing the engine lacks, so a new builtin fails the build until you add its
row. Set `MG_RT_LANG` to 0 to leave the table out. A firmware doesn't link the
table unless it calls it.

## Packed documents

`mg_rt_load_packed()` loads a document that a tool compressed, from internal
flash or from external storage, and it feeds the parser a piece at a time. The
decoder is 922 B of flash, the window is 1 KB of heap while it loads, and the
documents are about a third smaller. `MG_RT_PACKED` turns it off. The format,
the encoder, and the numbers are in [Compressed documents](COMPRESSED_DOCUMENTS.md).

## The subset for a static export

A tool can turn a document and its script into C that runs without the
runtime. That export targets the subset in this section. The runtime keeps
every item here stable, and changes it only with a note in this file.

**Tags.** `mgui`, `panel`, `label`, `button`, `checkbox`, `toggle`, `slider`,
`progress`, `separator`, `textfield`, `image`, `row`, `column`, `grid`,
`tabview`, `tab`, `keyboard`, and `dialog`.

**Attributes.** Every attribute in the schema table, including these on every
element: `id`, `x`, `y`, `w`, `h`, `hidden`, `disabled`, `opacity`, `font`,
`bg`, `color`, `radius`, `border`, `border-color`, `shadow`, `onclick`,
`onchange`, `onsubmit`, and `onchoice`. Also `goto="page"` and `back`, which
are a click handler that needs no script. The layout attributes `grow`,
`margin`, `self`, `row`, `col`, `row-span`, `col-span`, and `cell` are in the
subset.

**Script.** Variables, arrays with brackets, strings, `if`, `while`, `func`,
`return`, `print`, element members, `find`, `set`, `get`, `animate`,
`navigate`, `back`, `after`, `every`, `cancel`, `call`, `log`, and `begin()` and
`text()`.

**Runtime only.** A static export doesn't support these, because they need the
runtime to build or watch elements while the program runs:

- `append` and `remove`, and the methods `add` and `clear`.
- `bind`.
- `on`, which attaches a handler from a script. Use the `onclick` and `onchange`
  attributes instead.
- `store`.

A script that uses one of these still runs on the runtime.

**Limits of the subset.** These are differences between the runtime and the
export, and the export reports them:

- **Variable scope.** The runtime lets a function see the variables of the
  function that calls it. C can't, so the export stops with an error when a
  function uses a variable of its caller. Pass the value as an argument.
- **Array length.** The runtime accepts any expression as the length of an
  array, as in `array a[n + 1]`. The export needs a number that it can read
  when it builds, such as `array a[8]`.
- **Closed dialogs.** The runtime can open a closed dialog later, by appending
  it. The export has no append, so it skips a `dialog` that isn't `open="true"`
  and warns.
- **A dialog after an answer.** A dialog deletes itself when the user answers.
  After that, the runtime and the export agree: `mg_rt_find()` returns NULL
  for its id, a script's `find()` gives 0, and `get()` on a handle that the
  script kept gives 0 and writes "get: no such element or property" to the
  log. This holds for any element that was deleted.

**Classes and style rules.** The `class` attribute and `<style>` rules are in
the subset, but the export applies them when it builds, not when the program
runs. It folds each rule into the attributes of the elements, in the order that
the runtime uses: an attribute on the element beats a class rule, a class rule
beats a tag rule, and a later rule beats an earlier one. As in the runtime, an
element takes the last 8 rules that match it, and a rule has at most 8
declarations (`MG_RT_RULE_DECLS`). The exported code has no rules and no
classes.

## Lay out a document

Without a layout tag, every element sits at its `x` and `y`. Three tags place
their children for you.

```xml
<column padding="14" gap="10">
  <label>Title</label>
  <row w="452" h="34" gap="10" align="center">
    <button>Back</button>
    <label grow="1">Takes the space that is left</label>
    <button>Next</button>
  </row>
  <grid w="300" h="64" rows="28,28" cols="140,1fr" gap="8">
    <label row="0" col="0">Name</label>
    <textfield row="0" col="1"/>
  </grid>
</column>
```

`<row>` and `<column>` are flex containers. They lay out their children in the
order that the document lists them. A container fills its parent unless you give
it a size. A container inside another container fits its content instead,
unless you give it a `w` or a `h`, or set `autosize="false"`.

| Attribute | Values |
|---|---|
| `gap`, `padding` | Pixels between children, and inside the edge. |
| `justify` | `start`, `center`, `end`, `between`, `around`. Where the children sit along the container. |
| `align` | `start`, `center`, `end`, `stretch`. Where they sit across it. |
| `wrap` | Starts a new line when a child doesn't fit. |
| `autosize` | Sizes the container to fit its children. |

A child of a flex container can set `grow` (a share of the space that is left),
`margin` (pixels on every side), and `self` (`start`, `center`, `end`, or
`stretch`, to override the container's `align`).

`<grid>` takes `rows` and `cols`: lists of tracks, where `40` is 40 pixels and
`2fr` is two shares of the space that is left. A child of a grid sets `row` and
`col`, optionally `row-span` and `col-span`, and `cell` to say how it sits in
its cells (`fill`, `center`, `left`, `right`, `top`, `bottom`, `top-left`,
`top-right`, `bottom-left`, or `bottom-right`). A grid has up to
`MG_RT_GRID_TRACKS` rows and columns.

Percentages such as `w="100%"` are a share of the parent's whole size, before
its padding. Give a child inside a padded container an exact size.

## Run the demo

`examples/runtime` has two pages, `home.xml` and `settings.xml`, that use
styles, rows, columns, a grid, timers, added and removed elements, native
calls, and navigation. The simulator serves them. Build
`mgui_rt_demo`, and run it:

```powershell
cmake -S . -B out/build/demo
cmake --build out/build/demo --target mgui_rt_demo
out/build/demo/sim/mgui_rt_demo
```

Edit a page and run the demo again to see the change. `--pages <folder>` serves
your own pages, and `--shot file.bmp --click x,y` runs without a window, taps,
and saves the screen.

## Limits

- The parser reads a subset of XML: no DTDs and no namespaces. Its buffers
  have fixed sizes that you set with `MG_XML_BUF_MAX`, `MG_XML_ATTR_MAX`,
  `MG_XML_DEPTH_MAX`, and `MG_XML_TEXT_MAX`.
- The tests include a mutation fuzzer that loads thousands of damaged
  documents under the sanitizers.
- Scripts run on the thread that drives the UI, and timers run from `mg_rt_tick()`.
  There are no threads.
