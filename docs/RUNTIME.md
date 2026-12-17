# Runtime

The runtime turns an XML document into a live widget tree. The document is the
application: you load it at run time, the widgets appear, and your code or a
script reacts to events. It sits on top of the core library (see the [glossary](PORTING.md#glossary) for terms such as band and main context), and it is for
products that have the memory for it.

The core stays small. A firmware that doesn't link the runtime pays nothing for
it.

## Where to read next

- [Script language reference](RUNTIME_LANGUAGE.md): keywords, functions, methods, and events.
- [Tags and attributes reference](RUNTIME_TAGS.md): every tag and attribute, layout, tab views, dialogs, and the table that tools read.
- [Script examples](RUNTIME_EXAMPLES.md): short documents that show how to use the script, from a label and a button to timers, bindings, and `store`.
- [The subset for a static export](RUNTIME_EXPORT.md): what the C export of Studio supports.
- [Compressed documents](COMPRESSED_DOCUMENTS.md): the packed format.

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
`textfield`, `image`, `row`, `column`, `grid`, `tabview`, `tab`, `keyboard`, and
`dialog`. Each tag has more attributes, such as `min` and `max` on a slider. The
[tags and attributes reference](RUNTIME_TAGS.md) lists them all. Add your own tags by filling in a `mg_rt_tag_t`.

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
then carries only those widgets and only that part of the runtime. The more tags you leave out, the smaller the firmware. Features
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

### Themes

`<mgui theme="mui-dark">` sets the style of the whole display when the document
loads. The names are `light`, `dark`, `mono`, `mui-light`, and `mui-dark`, as in
`mg_style_light()` and its siblings. A document with no `theme`, or with a name
that the runtime doesn't know, keeps the current style. So a theme stays when
you go to a page that doesn't name one. It works in XML, packed documents,
compiled screens, and bundles.

`MG_RT_THEME=0` leaves it out. The documents still load.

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

A Cortex-M0+ firmware with the runtime, two tags, and the engine links to
41.5 KB of flash and 4.8 KB of RAM with the optional language features off, and
to 45.1 KB and 5.1 KB with them on (commit `5d3b201`). The engine keeps all of its data in one
block of memory that you give it. 2 KB runs small pages.

The language, its methods, and its functions are in [Script language reference](RUNTIME_LANGUAGE.md).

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

Scripts and handlers run in the main context, the one place that calls the
library, when it calls `mg_rt_load()`, `mg_rt_tick()`, or the input functions.
Don't call into the engine from an interrupt.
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

**How often to call `mg_rt_tick()`.** A timer fires at most once per call, and
it doesn't catch up. When a timer fires, its wait starts again at the full
period, and the time that passed beyond the period is lost. Call `mg_rt_tick()`
at least twice as often as your shortest timer period, and more often if you
need the time to be exact.

For example, a script calls `every(1000, "tick")`, and the loop calls
`mg_rt_tick(2500)` because a slow redraw delayed it:

- The timer fires once, not twice. It misses one period.
- The next wait is 1,000 ms from that call. The 500 ms beyond the second period
  is lost, so a counter of seconds runs slow.

If your loop can run slowly, don't count time by counting timer calls. Read a
clock in C, and give the value to the script with `call()`.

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

## Packed documents

`mg_rt_load_packed()` loads a document that a tool compressed, from internal
flash or from external storage, and it feeds the parser a piece at a time. The
loader is 1,016 B of flash, the window is 1 KB of heap while it loads, and the
documents are about a third smaller. `MG_RT_PACKED` turns it off. The format,
the encoder, and the numbers are in [Compressed documents](COMPRESSED_DOCUMENTS.md).

## Compiled screens

A tool can also compile a screen, so that the board reads it without the XML
parser. `mg_rt_load_screen()` loads one, and it builds the same widgets as the
XML would. Set `MG_RT_XML` to 0 to leave the parser out of your firmware. For
the format and the functions that go with it, see
[Compiled screens, the bundle, and script scopes](SCREEN_BUNDLE_DESIGN.md#the-compiled-screen).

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
- Scripts run in the main context, and timers run from `mg_rt_tick()`. The
  runtime starts no threads.
