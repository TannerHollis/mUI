# Runtime documents

The runtime is an optional layer on top of the core. It reads an XML document while your program
runs and builds the widgets that the document describes. The document is the user interface: you
can change a screen by changing a text, without compiling new C code for the widgets.

This chapter explains what a document is, how the runtime turns it into widgets, and what it costs.
You need it before you read about scripts, bundles, and the outputs of mUI Studio, because all of
them build on documents.

> **In this chapter:** You learn the following:
>
> - What the runtime is, and how a firmware chooses the tags that it links.
> - How to load a document, find its elements, and unload it.
> - How events, fonts, and images connect a document to your C code.
> - How style rules, classes, and themes set the look of a document.
> - What a document costs in memory, and which limits apply.

## The runtime in one page

The runtime lives in the `rt/` folder of the repository, apart from the core:

- `rt/include/mui/mui_rt.h` is the public header. Add `rt/include` to your include path.
- `rt/src/` holds the loader (`mui_rt.c`), the tags (`mui_rt_tags.c` and `mui_rt_widgets.c`), the XML parser (`mui_xml.c`),
  pages (`mui_rt_nav.c`), and the services that script engines share (`mui_rt_script.c`).
- `rt/ts/` and `rt/sc/` hold the two script engines, which
  [The script language](08-script-language.md) describes.

A firmware that doesn't link the runtime pays nothing for it. A firmware that links it still
chooses, tag by tag and feature by feature, what goes into the flash.

A document is XML text with the root element `<mui>`. Each element is a widget, each attribute is a
property, and text inside a `label` or a `button` is its text. The following document is the first
example in the [Runtime guide](../RUNTIME.md#write-a-document):

```xml
<mui>
  <panel id="card" x="10" y="10" w="50%" h="80" bg="#223344" radius="6">
    <label id="title" x="4" y="4" color="white">Hello</label>
    <button id="ok" x="4" y="30" onclick="on_ok">OK</button>
    <checkbox x="4" y="56" text="Remember" checked/>
  </panel>
  <slider id="vol" x="10" y="96" w="100" h="16" min="0" max="10" value="4"/>
</mui>
```

The following figure shows the path from that text to widgets.

![XML text goes through the parser and the loader to a tag object, which creates one widget in the tree, while the document record keeps ids, handlers, and styles](figures/07-xml-to-widgets.svg "From XML text to a widget tree")

> **Key idea:** The runtime creates ordinary core widgets. After the load, a `<slider>` is the same
> object that `mui_slider_create()` returns, and every core function works on it.

## Choose the tags to link

A tag is a `const mui_rt_tag_t` object. It has a name and up to three functions: `create` makes the
widget from the attributes, `text` receives the text inside the element, and `member` reads or
writes a number member that only this tag has, such as `selected` on a tab view.

The library provides one object for each tag, named `mui_rt_tag_` and the tag name:
`mui_rt_tag_mui`, `mui_rt_tag_panel`, `mui_rt_tag_label`, `mui_rt_tag_button`, `mui_rt_tag_checkbox`,
`mui_rt_tag_toggle`, `mui_rt_tag_slider`, `mui_rt_tag_progress`, `mui_rt_tag_separator`,
`mui_rt_tag_textfield`, `mui_rt_tag_image`, `mui_rt_tag_row`, `mui_rt_tag_column`, `mui_rt_tag_grid`,
`mui_rt_tag_tabview`, `mui_rt_tag_tab`, `mui_rt_tag_keyboard`, and `mui_rt_tag_dialog`. Each object
exists only if its widget is enabled with the matching `MUI_USE_*` switch of the core.

You pass the runtime a table of the tags that your documents may use. The following code registers
three tags:

```c
static const mui_rt_tag_t *const tags[] = {
    &mui_rt_tag_mui, &mui_rt_tag_label, &mui_rt_tag_button,
};
mui_rt_register(tags, 3);
```

The table must stay valid, so make it `static`. To replace the table, call `mui_rt_register()`
again. An element whose tag isn't in the table stops the load with the status `MUI_RT_E_TAG`.

> **Key idea:** A tag object that your code never names is never linked, and neither is its widget.
> Build with `-ffunction-sections -fdata-sections` and link with `--gc-sections`, or use link-time
> optimization, to get this effect.

Besides the tags, `mui_rt.h` has one switch for each feature of the runtime. Set a switch to 0 to
leave the feature out. The following table lists the switches that this chapter uses:

| Switch | What it controls |
|---|---|
| `MUI_RT_IDS` | `id` attributes and `mui_rt_find()` |
| `MUI_RT_HANDLERS` | `onclick`, `onchange`, and `onsubmit` |
| `MUI_RT_STYLE_ATTRS` | `bg`, `color`, `radius`, `border`, and `shadow` |
| `MUI_RT_CLASSES` | `<style>` rules and `class` attributes |
| `MUI_RT_THEME` | The `theme` attribute on `<mui>` |
| `MUI_RT_PERCENT` | Sizes and positions such as `w="50%"` |
| `MUI_RT_SCRIPTS` | `<script>` elements and the script engine hook |
| `MUI_RT_PAGES` | Named pages, `mui_rt_navigate()`, and `mui_rt_back()` |
| `MUI_RT_XML` | Loading XML text. With 0, the firmware loads only compiled screens. |

You can add a tag of your own: fill in a `mui_rt_tag_t` and put it in the table. The helpers
`mui_rt_attr()`, `mui_rt_attr_int()`, `mui_rt_attr_range()`, `mui_rt_attr_u8()`, `mui_rt_attr_bool()`,
and `mui_rt_attr_color()` read the attributes inside your `create` function.

> **Note:** The root tag had the name `mgui` before the library was renamed. To load documents from
> that time, register `mui_rt_tag_mgui` next to `mui_rt_tag_mui`.

## Write elements and attributes

Every element accepts a common set of attributes, whatever its tag. The following table lists the
ones that you use most:

| Attribute | Meaning |
|---|---|
| `id` | A name for the element, which `mui_rt_find()` and scripts use. |
| `x`, `y`, `w`, `h` | Position and size, relative to the parent: a number of pixels, or a percentage of the parent, such as `50%`. |
| `hidden`, `disabled` | Booleans. A bare attribute means true. |
| `opacity` | 0 to 255. |
| `font` | A font name, which your resolver turns into a font. |
| `class` | A list of class names, separated by spaces, that picks style rules. |
| `bg`, `color`, `radius`, `border`, `border-color`, `shadow` | The style of the element. |
| `onclick`, `onchange`, `onsubmit` | The name of a handler. |
| `goto`, `back` | A page change on a click, with no handler. |

The runtime reads values with these rules:

- A boolean is true for a bare attribute, `true`, `1`, or `yes`, and false for `false`, `0`, or
  `no`.
- A color is `#rgb`, `#rrggbb`, or one of the names `black`, `white`, `red`, `green`, `blue`,
  `yellow`, `orange`, `purple`, `gray`, `grey`, `cyan`, and `magenta`.
- Every number is kept between -32768 and 32767. A tag keeps a number in a smaller range where the
  widget stores it in a smaller type, so `radius="300"` becomes 255. No log line reports it.

Each tag adds attributes of its own, such as `min`, `max`, and `value` on a `slider`. Three tags,
`row`, `column`, and `grid`, place their children for you. The
[tags and attributes reference](../RUNTIME_TAGS.md#the-attributes-of-each-tag) has the full table
for every tag, with defaults and ranges, and
[Lay out a document](../RUNTIME_TAGS.md#lay-out-a-document) explains the layout tags. That table is
generated from the schema in `rt/src/mui_rt_schema.c`, and a test fails if the page falls behind
the code.

## Load and unload a document

The runtime has three ways to load XML text. All three give the same result: a `mui_rt_doc_t *`
that stands for the loaded document. The following code shows them:

```c
mui_rt_error_t error;

/* From memory. */
mui_rt_doc_t *doc = mui_rt_load(mui_screen(), xml, length, &error);

/* As it arrives, in chunks of any size. Widgets appear as their elements do. */
mui_rt_load_t *load = mui_rt_begin(mui_screen());
mui_rt_feed(load, chunk, chunk_length);
mui_rt_doc_t *doc = mui_rt_end(load, &error);

/* From an asset in flash or in external storage. */
mui_rt_doc_t *doc = mui_rt_load_asset(mui_screen(), &asset, size, &error);
```

The first argument is the parent object. The runtime makes one container under it, the size of the
parent, and builds the document inside that container. `mui_rt_root()` returns the container.

- `mui_rt_load()` takes a complete text in memory.
- `mui_rt_begin()`, `mui_rt_feed()`, and `mui_rt_end()` take the text in pieces, for example from a
  serial line. `mui_rt_abort()` throws a partial document away.
- `mui_rt_load_asset()` reads the text from an asset 64 bytes at a time, so a document in external
  flash never sits in RAM whole.

A failed load returns `NULL`, removes every widget that it built, and fills in the
`mui_rt_error_t`. The following table lists the status values:

| Status | Meaning |
|---|---|
| `MUI_RT_E_XML` | The text isn't well-formed. The field `xml` has the parser's reason. |
| `MUI_RT_E_TAG` | An element that no registered tag handles. |
| `MUI_RT_E_ATTR` | A value that the tag can't use, such as an `image` whose `src` the resolver doesn't know. |
| `MUI_RT_E_MEMORY` | The allocator has no room. |
| `MUI_RT_E_READ` | Storage failed, or a packed document or a compiled screen is damaged. |
| `MUI_RT_E_SCRIPT` | A script failed. The document still loaded, and the function returns it. |

The error also has the `line` of the text and the `tag` of the element. `mui_rt_error_text()` turns
an error into a short constant string, such as "unknown element".

To remove a document, call `mui_rt_unload()`. It deletes the widgets and frees everything that the
runtime allocated for the document.

> **Important:** Call the loaders and `mui_rt_unload()` from the main loop. Don't call
> `mui_rt_unload()` from an event handler of an element in the same document. To change the page
> from a handler, use `mui_rt_navigate()`, which waits for the next `mui_rt_tick()`.

The runtime has two more loaders, for documents that a tool prepared: `mui_rt_load_packed()` reads a
compressed document, and `mui_rt_load_screen()` reads a compiled screen with no XML parser. Both
build the same widgets. [Screens and bundles](09-screens-and-bundles.md) covers them.

### Show pages by name

An application usually has several documents, one for each page. With `MUI_RT_PAGES`, you give the
runtime a function that returns the XML of a page by name, and then you ask for pages by name. The
following code is from the [Runtime guide](../RUNTIME.md#pages):

```c
static const char *pages(const char *name, size_t *len, void *user)
{
    if (!strcmp(name, "home"))     { *len = sizeof home_xml - 1;     return home_xml; }
    if (!strcmp(name, "settings")) { *len = sizeof settings_xml - 1; return settings_xml; }
    return NULL;
}

mui_rt_set_pages(pages, NULL);
mui_rt_navigate("home");
for (;;) { mui_tick(ms); mui_rt_tick(ms); mui_refresh(); }
```

`mui_rt_navigate()` and `mui_rt_back()` record a request. The next `mui_rt_tick()` loads the new page
and unloads the old one, so a handler can change its own page. If the new page fails to load, the
runtime loads the old page again and sends the error to the log. In a document,
`<button goto="settings">` and `<button back>` change the page with no handler.

## Find elements by id

An element with an `id` can be found by name. The following code finds the slider of the first
example and reads its value:

```c
mui_obj_t *vol = mui_rt_find(doc, "vol");
if (vol) {
    int32_t value;
    const char *text;
    if (mui_rt_prop_get(vol, "value", &value, &text) == MUI_RT_PROP_NUM) { /* value is 4 */ }
}
```

The following functions work with ids:

- `mui_rt_find(doc, id)` searches one document. It returns `NULL` for an unknown id and for an
  element that has been deleted.
- `mui_rt_find_any(id)` searches every loaded document, the newest first.
- `mui_rt_id(obj)` returns the `id` of an element, or `NULL`.
- `mui_rt_each_id(doc, fn, user)` calls `fn` for every element that has an `id`.

The object that you get is a core widget, so you can call `mui_slider_set()` or any other core
function on it. The functions `mui_rt_prop_get()`, `mui_rt_prop_set_num()`, and
`mui_rt_prop_set_str()` reach the same properties by name: `x`, `y`, `w`, `h`, `hidden`, `enabled`,
`opacity`, `text`, `checked`, and `value`. Script engines use them, and your code can too.

> **Limitation:** The runtime doesn't check that an `id` is unique. `mui_rt_find()` walks a linked
> list of the ids, so its time grows with the number of ids in the document.

### Change a loaded document

C code can add and remove elements after the load:

- `mui_rt_append(parent_id, xml, len, &error)` parses an XML fragment and adds its elements as the
  last children of the element with that `id`. An empty `parent_id` means the root of the newest
  document. `mui_rt_append_to()` does the same for an object that you hold.
- `mui_rt_remove(id)` and `mui_rt_remove_obj(obj)` delete an element and everything under it, and
  forget their ids. They are safe in an event handler. They refuse the root of a document.

A fragment can use any tag, attribute, class, and handler, but not `<script>` or `<style>`. If any
part of a fragment fails, the runtime takes back what the fragment added, so a failure changes
nothing.

## Handle events from a document

The attributes `onclick`, `onchange`, and `onsubmit` name a handler. The name is text, and the
runtime doesn't know what it means. You choose who receives the names:

- **A table of C functions.** `mui_rt_set_handlers()` installs a table of names and callbacks.
- **A dispatcher.** `mui_rt_set_dispatch()` installs one function that receives the element, the
  event, and the name for every event. A script engine installs itself here, which is how
  `onclick="on_ok"` reaches a function in a script.

The following code handles the `onclick="on_ok"` of the first example in C:

```c
static void on_ok(mui_obj_t *obj, mui_event_t event, void *user) { /* ... */ }
static const mui_rt_handler_entry_t handlers[] = { { "on_ok", on_ok } };
mui_rt_set_handlers(handlers, 1);
```

A handler attribute runs only when its tag sends that event. A `button` sends `click`, and a
`slider`, a `checkbox`, and a `toggle` send `change`. A `textfield` sends `change` and `submit`. A
`dialog` has `onchoice`, which the runtime treats as the click of the dialog. The rows of kind
"sends" in the [tags and attributes reference](../RUNTIME_TAGS.md#the-attributes-of-each-tag) list
the events of every tag.

To set a handler after the load, call `mui_rt_on(obj, MUI_EV_CLICKED, "name")`. The name is copied
and stays with the document.

> **Note:** A name that the handler table doesn't have is ignored without an error. Check the
> spelling in the document against the table when a button does nothing.

## Supply fonts and images

A document refers to fonts and images by name, as in `font="title"` and `<image src="logo"/>`. The
runtime doesn't know where they are. You supply them with one function, the resolver:

```c
static const void *resolve(char kind, const char *name, void *user) { /* ... */ }
mui_rt_set_resolver(resolve, NULL);
```

`kind` is `'f'` for a font or `'i'` for an image. Return a pointer to a `mui_font_t` or a
`mui_image_t`, or `NULL` if you don't have the name. Set the resolver before you load a document.

The two kinds fail in different ways:

- A `font` that the resolver doesn't know leaves the element with its default font, and the load
  goes on.
- An `image` whose `src` the resolver doesn't know stops the load with `MUI_RT_E_ATTR`, because the
  widget can't exist without its picture.

The `font` attribute isn't inherited. It sets the font of that element only. For how to make fonts
and images, see [Rendering](05-rendering.md).

## Style a document

An element takes its look from three places, from the weakest to the strongest: the style of the
display, the rules of a `<style>` element, and its own attributes.

### Style attributes

The attributes `bg`, `color`, `radius`, `border`, `border-color`, and `shadow` change the style of
one element. The element starts from a copy of the style that it would have inherited, and then it
changes the values that it names. Its descendants that have no style of their own draw with the
result. Each widget draws only some of the style: a `label` uses `color`, and a `slider` uses
`bg`. The table of
[what a tag draws](../RUNTIME_TAGS.md#the-attributes-of-each-tag) lists them.

These attributes need `MUI_RT_STYLE_ATTRS` in the runtime and `MUI_CFG_OBJ_STYLE` in the core. The
attributes `border` and `shadow` also need `MUI_CFG_BORDER` and `MUI_CFG_SHADOW`.

### Style rules and classes

A `<style>` element holds rules that set the style attributes of many elements at once. The
following document is from the [Runtime guide](../RUNTIME.md#style-a-document):

```xml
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

A selector is a tag name or `.class`. An element can have several classes, separated by spaces. The
properties that a rule can set are the six style attributes. The runtime resolves a conflict in
this order:

1. An attribute on the element beats every rule.
2. A class rule beats a tag rule.
3. Between two rules of the same kind, the later one in the sheet wins.

In the example, the **Save** button gets `radius` 9 from `.primary` and `border` 1 from `button`.
The **Delete** button gets `radius` 12 from its own attribute, `bg` red from `.danger`, and
`border` 1 from `button`.

> **Important:** Put the `<style>` element before the elements that use it. The runtime applies the
> rules to each element when the element starts, so a rule that comes later has no effect on the
> elements before it.

A rule that the runtime can't read is skipped, and the load goes on. This is not CSS: there are no
combined selectors, no `#id` selectors, and no properties besides the six. `MUI_RT_CLASSES` set to 0
leaves the feature out.

### Themes

The `theme` attribute on `<mui>` sets the style of the whole display when the document loads:

```xml
<mui theme="mui-dark">
  <label>Dark</label>
</mui>
```

The names are `light`, `dark`, `mono`, `mui-light`, and `mui-dark`. They call `mui_style_light()`,
`mui_style_dark()`, `mui_style_mono()`, `mui_style_mui_light()`, and `mui_style_mui_dark()`, which
[Widgets and style](06-widgets-and-style.md) describes.

A document with no `theme`, or with a name that the runtime doesn't know, keeps the current style.
So a theme stays when you go to a page that doesn't name one, and a document from a newer tool
still loads. The test `tests/test_rt_theme.c` checks all five names for XML text, packed documents,
compiled screens, and bundles.

`MUI_RT_THEME` set to 0 leaves the feature out. The documents still load, and the attribute does
nothing.

### Worked example: from text to widgets

This example follows the first document of this chapter through the runtime, on a display that is
320 pixels wide and 240 pixels high.

1. The firmware registers six tags: `mui_rt_tag_mui`, `mui_rt_tag_panel`, `mui_rt_tag_label`,
   `mui_rt_tag_button`, `mui_rt_tag_checkbox`, and `mui_rt_tag_slider`. It installs the handler table
   with `on_ok`, and it calls `mui_rt_load(mui_screen(), xml, length, &error)`.
2. `mui_rt_load()` allocates the load state and the document record, and it creates the document's
   container, 320 by 240, under the screen.
3. The parser reports the start of `<mui>`. The loader finds `mui_rt_tag_mui` in the table and calls
   its `create`, which makes an invisible container that fills its parent.
4. The parser reports the start of `<panel>` with seven attributes. The tag's `create` calls
   `mui_panel_create()`. Then the loader applies the common attributes: `x` and `y` are 10, `w` is
   50% of the parent's 320 pixels, which is 160, and `h` is 80. It adds `card` to the list of ids.
   Because the element has `bg` and `radius`, the loader allocates one style block, copies the
   inherited style into it, sets the radius to 6, and gives the panel the color `#223344`.
5. The `<label>` arrives. Its `create` makes a label with an empty text, and the loader records the
   id `title` and a style block for `color="white"`. The parser then reports the text `Hello`, and at
   the end of the element the tag's `text` function sets the text and sizes the label to fit it,
   because the document gave no `w` or `h`.
6. The `<button>` arrives in the same way. For `onclick="on_ok"`, the loader allocates a handler
   record with the name `on_ok` and sets the runtime's own callback on the button.
7. The `<checkbox>` has its text in an attribute. An attribute value is valid only during the call,
   and the checkbox keeps the pointer that it gets, so the tag copies the text with `mui_rt_keep()`.
   The copy lives as long as the document. The bare `checked` attribute is true.
8. The `<slider>` is a child of `<mui>`, after the panel ends. Its `create` reads `min` 0 and `max`
   10, makes the slider, and sets the value 4.
9. `mui_rt_end()` frees the load state and returns the document. The tree now has the container,
   the root, the panel with three children, and the slider.

After the load, `mui_rt_find(doc, "vol")` returns the slider. When the user presses **OK**, the
button calls the runtime's callback, which looks up `on_ok` in your table and calls it with the
button.

If the firmware had not registered `mui_rt_tag_checkbox`, the load would stop at step 7. The runtime
would delete the panel, the label, and the button, return `NULL`, and report `MUI_RT_E_TAG` with the
tag `checkbox` and the line 5.

> **Try it:** The demo in `examples/runtime` has two pages, `home.xml` and `settings.xml`. Build the
> target `mui_rt_demo`, run it, edit a page, and run it again to see the change. The steps are in
> [Run the demo](../RUNTIME.md#run-the-demo).

## Add a script

A document can carry code in a `<script>` element. The runtime collects the scripts while it parses
and runs them in document order after the whole document has loaded, so a script can use any
element, wherever it sits. A script that fails doesn't stop the others or the document: the load
succeeds, and `error.status` is `MUI_RT_E_SCRIPT`.

The runtime knows no language itself. It hands each script to a script engine, and it gives every
engine the same services: timers, the log, pages, and the functions that read and write properties
by name. [The script language](08-script-language.md) describes the two engines of the repository.

## Count the memory

The runtime uses the allocator that you gave the core, so documents share the heap with your
widgets.

- **While it loads.** The load state holds the parser and its fixed buffers. The
  [Runtime guide](../RUNTIME.md#memory) gives about 1 KB, which the runtime frees when the load
  ends. A script or a style sheet is collected in a buffer that grows by doubling, up to
  `MUI_RT_SCRIPT_MAX`, and that buffer is freed too.
- **While it is loaded.** Besides the widgets, the document keeps a small record, one block for
  each `id`, one for each element that has a handler, one for each element that has a style
  attribute or a matching rule, one for each style rule, and one for each text that a tag kept
  with `mui_rt_keep()`.
- **After you unload it.** `mui_rt_unload()` frees all of it.

> **Limitation:** What an added element needs for its style, handlers, and text stays with its
> document until you unload the document, even after you remove the element. A page that adds and
> removes elements all day grows by a few dozen bytes each time. Reuse elements where you can, and
> use `hidden` for rows that come and go.

For flash, the size tests measure one whole firmware: a Cortex-M0+ build with the core, the runtime,
two tags, and the TinyScript engine. It links to 41,594 bytes of flash and 4,788 bytes of RAM with
the optional features off. [Measure the size](13-build-test-extend.md#measure-the-size) has both
rows. The tests compile and measure that firmware, but nothing in this repository has run on a physical board.

## Know the limits

The parser reads the XML that user interfaces need: elements, attributes in single or double
quotes, text, comments, CDATA sections, processing instructions, the five standard entities, and
numeric references. It doesn't read DTDs or namespaces. It checks that end tags match.

The runtime keeps its buffers at fixed sizes. The following table lists the defaults, which you can
change when you build:

| Limit | Default | Switch |
|---|---|---|
| A tag with its attribute names and values | 384 bytes | `MUI_XML_BUF_MAX` |
| Attributes on one element | 16 | `MUI_XML_ATTR_MAX` |
| Depth of nested elements | 16 | `MUI_XML_DEPTH_MAX` |
| Text inside one element | 255 bytes, and the rest is dropped | `MUI_RT_TEXT_MAX` |
| One script or style sheet | 8,192 bytes | `MUI_RT_SCRIPT_MAX` |
| Declarations in one style rule | 8 | `MUI_RT_RULE_DECLS` |
| Rows or columns in one `<grid>` | 16 | `MUI_RT_GRID_TRACKS` |
| Page name | 23 bytes | `MUI_RT_PAGE_NAME` |
| Pages that `mui_rt_back()` can return to | 4 | `MUI_RT_NAV_DEPTH` |

A document that breaks one of the first three limits fails to load with `MUI_RT_E_XML`. A script
that is too long fails the load with `MUI_RT_E_MEMORY`.

Style rules have a few fixed sizes that no switch changes: a selector holds at most 23 bytes, a
property name 13, and a value 23. A rule or a declaration that is longer is skipped. For one
element, the runtime applies at most 8 matching class rules and 8 matching tag rules, and it keeps
the later ones.

The following points are about what is tested, not about sizes:

- The tests load documents on a PC, for every pixel format. They include a mutation fuzzer that
  loads thousands of damaged documents under the sanitizers.
- Firmware with the runtime is compiled and measured for Cortex-M0 and Cortex-M0+. It has not run
  on a physical board.
- The runtime starts no threads. Loading, handlers, and scripts all run in the main context, in
  your calls to the loaders, to `mui_rt_tick()`, and to the input functions.

## What to remember

- A document is XML with the root `<mui>`. Each element becomes one ordinary core widget, and the
  firmware links only the tags that it registers with `mui_rt_register()`.
- A load either returns a document or removes everything that it built and reports the status, the
  line, and the element.
- The document names its handlers, fonts, and images. Your code supplies them with a handler table
  or a dispatcher and with a resolver.
- An attribute beats a class rule, a class rule beats a tag rule, and a `theme` on `<mui>` sets the
  style of the whole display until another document names one.

Next, [The script language](08-script-language.md) explains the two languages that give a document
its behavior, and how to choose between them.
