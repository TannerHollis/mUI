# Runtime screens

The runtime is an optional layer on top of the core. It loads a compiled screen while your program
runs and builds the widgets that the screen describes. The screen is the user interface: you can
change it in mUI Studio and load the new version, without compiling new C code for the widgets.

This chapter explains what a screen is, how the runtime turns it into widgets, and what it costs.
You need it before you read about scripts, bundles, and the outputs of mUI Studio, because all of
them build on screens.

> **In this chapter:** You learn the following:
>
> - What the runtime is, and how a firmware chooses the tags that it links.
> - How to load a screen, find its elements, and unload it.
> - How events, fonts, and images connect a screen to your C code.
> - How style rules, classes, and themes set the look of a screen.
> - What a screen costs in memory, and which limits apply.

## The runtime in one page

The runtime lives in the `rt/` folder of the repository, apart from the core:

- `rt/include/mui/mui_rt.h` is the public header. Add `rt/include` to your include path.
- `rt/src/` holds what goes into the firmware: the loader, the tags, pages, bundles, and the VM that
  runs the scripts, which [The script language](08-script-language.md) describes.
- `rt/sc/` and `rt/tools/` hold the compilers, which run on your computer.

A firmware that doesn't link the runtime pays nothing for it. A firmware that links it still
chooses, widget by widget and feature by feature, what goes into the flash.

You make a screen in mUI Studio, which saves it as markup: each element is a widget, each attribute
is a property, and text inside a `label` or a `button` is its text. On your computer, the compiler
turns the markup into a compiled screen, and the device loads only that. The following screen is
the first example in the [Runtime guide](../RUNTIME.md#write-a-document):

```screen
<mui>
  <panel id="card" x="10" y="10" w="50%" h="80" bg="#223344" radius="6">
    <label id="title" x="4" y="4" color="white">Hello</label>
    <button id="ok" x="4" y="30" onclick="on_ok">OK</button>
    <checkbox x="4" y="56" text="Remember" checked/>
  </panel>
  <slider id="vol" x="10" y="96" w="100" h="16" min="0" max="10" value="4"/>
</mui>
```

The following figure shows the path from that screen to widgets.

![The screen is compiled on the computer into records, which the loader reads on the device and turns into one widget each in the tree, while the document record keeps ids, handlers, and styles](figures/07-screen-to-widgets.svg "From a screen to a widget tree")

> **Key idea:** The runtime creates ordinary core widgets. After the load, a `<slider>` is the same
> object that `mui_slider_create()` returns, and every core function works on it.

## Start the runtime

Start the library first, as [Memory](12-memory.md) shows, and then the runtime. One structure has everything that it needs:

```c
const mui_rt_app_t app = {
    .bundle = ui_bundle,                /* the screens, fonts, images, and scripts */
    .start = "home",                    /* the first page */
    .log = print_line,                  /* hears why something failed */
};
if (!mui_rt_begin(&app)) error();

for (;;) {
    read_touch();
    mui_tick(elapsed_ms());             /* also runs the scripts and changes the pages */
    mui_refresh_step();
}
```

`mui_rt_begin()` opens the bundle, starts its scripts, and shows the first page. The other members are for handlers, `board` functions,
and tags of your own, which this chapter and the next one explain.

> **Important:** Don't call `mui_deinit()` or `mui_rt_end()` from a `board` function, because the script that called it is still running. Set a flag, and stop in your main loop.

## Tags

A *tag* is the name of an element, such as `slider`. Every widget that is in your build has its tag, so there is nothing to register. To leave a widget
out, set its switch to 0, as [Choose your features](11-choose-your-features.md) shows. A screen that uses it then doesn't load, and the error is `MUI_RT_E_TAG`.

In the code, a tag is a `const mui_rt_tag_t` object. It has a number, `MUI_RT_TAG_*`, which the compiler writes in place of the name, and up to four functions:

- `create` makes the widget from the values that the compiler wrote.
- `text` receives the text inside the element.
- `member` reads or writes a number that only this tag has, such as `selected` on a tab view.
- `place`, for a container, places each child from values such as `grow` or `row`.

You can add a tag of your own. It has two halves: a `mui_rt_tag_t` on the board, with a number from
128 to 254, and an entry for the compiler on your computer, which you give it with
`mui_bundle_set_tags()`. The entry names the tag, its number, and its arguments in order, such as
`"value:i caption:s"`. Inside `create`, read the arguments in that order with `mui_rt_u8()`,
`mui_rt_i16()`, `mui_rt_u32()`, and `mui_rt_str()`. A read past the arguments gives 0 or an empty
string. Give the table of your tags to `mui_rt_begin()` in `tags`. Studio needs the same entry to compile your screens, and when you change the list, compile
the screens again. [Add your own tag](../RUNTIME.md#add-your-own-tag) has the full example.

## Elements and attributes

Studio's **Properties** panel shows the attributes of the element that you select. Every element
accepts a common set of attributes, whatever its tag. The following table lists the ones that you
use most:

| Attribute | Meaning |
|---|---|
| `id` | A name for the element, which `mui_rt_find()` and scripts use. |
| `x`, `y`, `w`, `h` | Position and size, relative to the parent: a number of pixels, or a percentage of the parent, such as `50%`. |
| `hidden`, `disabled` | Booleans. A bare attribute means true. |
| `opacity` | 0 to 255. |
| `font` | The name of a font in the bundle, or of one that your code supplies. |
| `class` | A list of class names, separated by spaces, that picks style rules. |
| `bg`, `color`, `radius`, `border`, `border-color`, `shadow` | The style of the element. |
| `onclick`, `onchange`, `onsubmit` | The name of a handler. |
| `goto`, `back` | A page change on a click, with no handler. |

The compiler reads values with these rules:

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
generated from the schema in `rt/tools/mui_rt_schema.c`, and a test fails if the page falls behind
the code. Studio reads the same schema, so its **Properties** panel offers only what the runtime
reads.

## Compile and load a screen

Studio compiles your screens when it builds a bundle, which
[Screens and bundles](09-screens-and-bundles.md) describes. To compile one screen without Studio,
use the `mui_screen` tool, which the build makes from `rt/tools/mui_screen.c` when `MUI_BUILD_TOOLS` is on. The following
command writes a C array `home_screen` to `home.h`:

```sh
mui_screen home.screen home.h home_screen
```

To check the screen against what your firmware includes, give the tool a profile of it. The
following command compiles for the **Standard** preset with the grid left out and at most 4 tabs:

```sh
mui_screen --preset Standard --off "MUI_USE_GRID" --limit MUI_MAX_TABS=4 home.screen home.bin
```

The compiler then refuses the first element that the firmware would refuse, with its line. In C,
`mui_bundle_set_profile()` sets the same profile before `mui_bundle_compile_screen()`. For the rules,
see [Check screens and scripts against a firmware](../RUNTIME_TARGET.md#check-screens-and-scripts-against-a-firmware).

On the device, `mui_rt_load_screen()` loads the compiled screen from an asset in memory or in
external storage. The result is a `mui_rt_doc_t *`, which stands for the loaded screen:

```c
#include "home.h"

mui_rt_error_t error;
const mui_asset_t asset = MUI_ASSET_MEM(home_screen);
mui_rt_doc_t *doc = mui_rt_load_screen(mui_screen(), &asset, sizeof home_screen, &error);
```

The first argument is the parent object. The runtime makes one container under it, the size of the
parent, and builds the screen inside that container. `mui_rt_root()` returns the container. The
loader reads one element at a time, so a screen in external flash never sits in RAM whole.

A mistake in the markup stops the compile on your computer, which reports the line. On the device,
a failed load returns `NULL`, removes every widget that it built, and fills in the
`mui_rt_error_t`. The following table lists the status values that a load can return:

| Status | Meaning |
|---|---|
| `MUI_RT_E_TAG` | An element whose widget isn't in the build. The error's `tag` is `#` and the number. |
| `MUI_RT_E_ATTR` | A value that the tag can't use. |
| `MUI_RT_E_RESOURCE` | A font or an image that nobody has. The error's `tag` is its name. |
| `MUI_RT_E_MEMORY` | The screen's memory has no room, or the screen nests too deep. |
| `MUI_RT_E_READ` | Storage failed, or the compiled screen is damaged or of another format. |
| `MUI_RT_E_FEATURE` | The screen needs a feature that the firmware leaves out. The error's `tag` names the switch. |

The error also has the `tag` of the element. `mui_rt_error_text()` turns an error into a short
constant string, such as "unknown element".

To remove a screen, call `mui_rt_unload()`. It deletes the widgets and frees everything that the
runtime allocated for the screen.

> **Important:** Call `mui_rt_load_screen()` and `mui_rt_unload()` from the main loop. Don't call
> `mui_rt_unload()` from an event handler of an element in the same screen. To change the page
> from a handler, use `mui_rt_navigate()`, which waits for the next `mui_tick()`.

### Show pages by name

An application usually has several screens, one for each page. Usually, a bundle holds them, and `mui_rt_begin()` is all that
you need. Without a bundle, you give the runtime a function that returns the compiled screen of a page by name. The following code is from the [Runtime guide](../RUNTIME.md#pages):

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

`mui_rt_navigate()` and `mui_rt_back()` record a request. The next `mui_tick()` unloads the old
page and then loads the new one, so a handler can change its own page. A page that doesn't exist
changes nothing. If the new page fails to load, the runtime loads the old page again and sends the
error to the log. A button with `goto="settings"`
or `back` changes the page with no handler. For the bundle, see [Screens and bundles](09-screens-and-bundles.md).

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

- `mui_rt_find(doc, id)` searches one screen. It returns `NULL` for an unknown id and for an
  element that has been deleted.
- `mui_rt_find_any(id)` searches every loaded screen, the newest first.
- `mui_rt_id(obj)` returns the `id` of an element, or `NULL`.
- `mui_rt_each_id(doc, fn, user)` calls `fn` for every element that has an `id`.

The object that you get is a core widget, so you can call `mui_slider_set()` or any other core
function on it. The functions `mui_rt_prop_get()`, `mui_rt_prop_set_num()`, and
`mui_rt_prop_set_str()` reach the same properties by name: `x`, `y`, `w`, `h`, `hidden`, `enabled`,
`opacity`, `text`, `checked`, and `value`. Script engines use them, and your code can too.

> **Limitation:** The runtime doesn't check that an `id` is unique. `mui_rt_find()` walks a linked
> list of the ids, so its time grows with the number of ids in the screen.

### Change a loaded screen

C code can add and remove elements after the load:

- `mui_rt_add(parent, "Row")` adds a copy of the template `Row` as the last child of `parent`, or
  of the current screen if `parent` is `NULL`. A template is a small screen with one element, which
  you design in Studio. The bundle holds the templates, and a firmware without a bundle lists them
  with `mui_rt_set_templates()`. The call returns the copy, or `NULL`.
- `mui_rt_part(copy, "title")` finds a part of a copy by its `id`, and `mui_rt_copy_of(obj)` finds
  the copy that an object is in, so that a handler reaches the other parts of the copy it serves.
- `mui_rt_remove(id)` and `mui_rt_remove_obj(obj)` delete an element and everything under it, and
  forget their ids. They are safe in an event handler. They refuse the root of a screen.

A fragment can use any tag, attribute, class, and handler, but not `<script>` or `<style>`. If any
part of a fragment fails, the runtime takes back what the fragment added, so a failure changes
nothing.

## Handle events from a screen

The attributes `onclick`, `onchange`, and `onsubmit` name a handler. The name is text, and the
runtime doesn't know what it means. You choose who receives the names:

- **A table of C functions.** It has names and callbacks. When a script has a function with the same name, the script's function runs.
- **A dispatcher.** `mui_rt_set_dispatch()` installs one function that receives the element, the
  event, and the name for every event. A script engine installs itself here, which is how
  `onclick="on_ok"` reaches a function in a script.

The following code handles the `onclick="on_ok"` of the first example in C:

```c
static void on_ok(mui_obj_t *obj, mui_event_t event, void *user) { /* ... */ }
static const mui_rt_handler_entry_t handlers[] = { { "on_ok", on_ok } };
```

Give the table to `mui_rt_begin()` in `handlers` and `handler_count`, or call `mui_rt_set_handlers()`.

A handler attribute runs only when its tag sends that event. A `button` sends `click`, and a
`slider`, a `checkbox`, and a `toggle` send `change`. A `textfield` sends `change` and `submit`. A
`dialog` has `onchoice`, which the runtime treats as the click of the dialog. The rows of kind
"sends" in the [tags and attributes reference](../RUNTIME_TAGS.md#the-attributes-of-each-tag) list
the events of every tag.

To set a handler after the load, call `mui_rt_on(obj, MUI_EV_CLICKED, "name")`. The name is copied
and stays with the screen.

> **Note:** A name that the handler table doesn't have is ignored without an error. Check the
> spelling in the screen against the table when a button does nothing.

## Supply fonts and images

A screen refers to fonts and images by name, as in `font="title"` and `<image src="logo"/>`. The
runtime finds them in the bundle, so with a bundle you have nothing to do.

If your fonts and images are elsewhere, for example in your firmware, write one function, the *resolver*. The runtime asks it first, and then the bundle:

```c
static const void *resolve(char kind, const char *name, void *user) { /* ... */ }
```

`kind` is `'f'` for a font or `'i'` for an image. Return a pointer to a `mui_font_t` or a
`mui_image_t`, or `NULL` if you don't have the name. Give the function to `mui_rt_begin()` in `resolve`.

If nobody has the font or the image, the load stops with `MUI_RT_E_RESOURCE` and the name.

The `font` attribute isn't inherited. It sets the font of that element only. For how to make fonts
and images, see [Rendering](05-rendering.md).

## Style a screen

An element takes its look from three places, from the weakest to the strongest: the style of the
display, the rules of a `<style>` element, and its own attributes.

### Style attributes

The attributes `bg`, `color`, `radius`, `border`, `border-color`, and `shadow` change the style of
one element. The element starts from a copy of the style that it would have inherited, and then it
changes the values that it names. Its descendants that have no style of their own draw with the
result. Each widget draws only some of the style: a `label` uses `color`, and a `slider` uses
`bg`. The table of
[what a tag draws](../RUNTIME_TAGS.md#the-attributes-of-each-tag) lists them.

These attributes need `MUI_USE_STYLES`, and `shadow` also needs `MUI_USE_SHADOW`.

### Style rules and classes

A `<style>` element holds rules that set the style attributes of many elements at once. In Studio,
choose **View > Styles** to edit them. The following screen is from the
[Runtime guide](../RUNTIME.md#style-a-document):

```screen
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
properties that a rule can set are the six style attributes. The compiler applies the rules on
your computer, so the device gets each element's own values and has no code for rules or classes.
It resolves a conflict in this order:

1. An attribute on the element beats every rule.
2. A class rule beats a tag rule.
3. Between two rules of the same kind, the later one in the sheet wins.

In the example, the **Save** button gets `radius` 9 from `.primary` and `border` 1 from `button`.
The **Delete** button gets `radius` 12 from its own attribute, `bg` red from `.danger`, and
`border` 1 from `button`.

> **Important:** Put the `<style>` element before the elements that use it. A rule that comes later
> has no effect on the elements before it.

A rule that the compiler can't read is skipped. This is not CSS: there are no combined selectors, no
`#id` selectors, and no properties besides the six. A screen with rules needs only what its values
need, such as `MUI_USE_STYLES`.

### Themes

The `theme` attribute on `<mui>` sets the style of the whole display when the screen loads.

The names are `light`, `dark`, `mono`, `mui-light`, and `mui-dark`. They call `mui_style_light()`,
`mui_style_dark()`, `mui_style_mono()`, `mui_style_mui_light()`, and `mui_style_mui_dark()`, which
[Widgets and style](06-widgets-and-style.md) describes.

A screen with no `theme`, or with a name that the runtime doesn't know, keeps the current style.
So a theme stays when you go to a page that doesn't name one, and a screen from a newer tool
still loads. The test `tests/test_rt_theme.c` checks all five names.

Themes need `MUI_USE_STYLES`.

### Worked example: from a screen to widgets

This example follows the first screen of this chapter through the runtime, on a display that is
320 pixels wide and 240 pixels high.

1. On your computer, the compiler reads the markup and writes the operations of each element: the
   tag number with the tag's own arguments, then its position, id, handlers, and style, all resolved
   to numbers. A mistake in the markup stops here, with the line.
2. The firmware has the panel, the label, the button, the checkbox, and the slider in its build. It
   installs the handler table with `on_ok`, and it calls `mui_rt_load_screen()`.
3. The loader reads the header, allocates the document record, and creates the screen's container, 320 by 240,
   under the display's screen.
4. The first `NEW` is `<mui>`. The loader finds the tag by its number and calls its
   `create`, which makes an invisible container that fills its parent.
5. The `<panel>` arrives with its position, id, and style. The tag's `create` calls `mui_panel_create()`. Then the
   loader applies the common attributes: `x` and `y` are 10, `w` is 50% of the parent's 320 pixels,
   which is 160, and `h` is 80. It adds `card` to the list of ids. Because the element has `bg` and
   `radius`, the loader allocates one style block, copies the inherited style into it, sets the
   radius to 6, and gives the panel the color `#223344`.
6. The `<label>` arrives. Its `create` makes a label, the loader records the id `title` and a
   style block for `color="white"`, and the tag's `text` function sets the text `Hello` and sizes
   the label to fit it, because the screen gave no `w` or `h`.
7. The `<button>` arrives in the same way. For `onclick="on_ok"`, the loader allocates a handler
   record with the name `on_ok` and sets the runtime's own callback on the button.
8. The `<checkbox>` has its text in an attribute. The checkbox keeps the pointer that it gets, so
   the tag copies the text with `mui_rt_keep()`. The copy lives as long as the screen. The bare
   `checked` attribute is true.
9. The `<slider>` is a child of `<mui>`, after the panel ends. Its `create` reads `min` 0 and `max`
   10, makes the slider, and sets the value 4. The loader returns the document.

After the load, `mui_rt_find(doc, "vol")` returns the slider. When the user presses **OK**, the
button calls the runtime's callback, which looks up `on_ok` in your table and calls it with the
button.

If the build had `MUI_USE_CHECKBOX` set to 0, the load would stop at step 8. The runtime
would delete the panel, the label, and the button, return `NULL`, and report `MUI_RT_E_TAG` with the
number of the tag.

> **Try it:** The demo in `examples/runtime` has two pages, `home.screen` and `settings.screen`. It
> compiles them when it starts. Build the target `mui_rt_demo`, run it, change a page, and run it
> again to see the change. The steps are in [Run the demo](../RUNTIME.md#run-the-demo).

## Add a script

A screen can carry code in a `<script>` element. A tool on your computer compiles the scripts of
all screens into one image, which goes into the bundle, and the compiled screen holds no script
text. The engine starts a page's script when the page shows, after the whole screen has loaded, so
a script can use any element, wherever it sits. Script errors go to the log that you set with
`mui_rt_set_log()`.

The runtime knows no language itself. It hands each script to a script engine, and it gives the
engine its services: timers, the log, pages, and the functions that read and write properties by
name. The engine of the repository is the `muis` VM, which
[The script language](08-script-language.md) describes.

## Count the memory

The screen is the part whose size depends on your pages. Its memory is the one that you gave to
`mui_begin()` for the screen, as [Memory](12-memory.md) explains. Each screen's widgets, records, and template copies come
from it. Timers, the page history, and animations have fixed tables.

- **While it loads.** The loader allocates nothing but the screen itself. From memory that the processor maps, it reads
  the operations in place. From external storage, it reads each one through a window of
  `MUI_MAX_WINDOW` bytes, 288, on the stack. A load takes about `MUI_MAX_WINDOW` + 12 ×
  `MUI_MAX_DEPTH` + 64 bytes of stack, about 550 bytes, and frees it when it ends.
- **While it is loaded.** Besides the widgets, the screen keeps a small record, one block for
  each `id`, one for each element that has a handler, one for each element that has a style, and
  one for each text that a tag kept with `mui_rt_keep()`.
- **After you unload it.** `mui_rt_unload()` frees all of it.

When the memory is full, the load fails with `MUI_RT_E_MEMORY` and gives back all that it took. Size
the screen's memory for your largest page: pages swap one at a time, so it never holds two. On the
board, call `mui_mem_peak()` after your largest page loads: it returns the most that the screen
held.

> **Limitation:** What an added element needs for its style, handlers, and text stays with its
> screen until you unload the screen, even after you remove the element. A page that adds and
> removes elements all day grows by a few dozen bytes each time. Reuse elements where you can, and
> use `hidden` for rows that come and go.

For flash, the size tests measure one whole firmware: a Cortex-M0+ build with the core, the runtime,
two tags, and the script VM. [Measure the size](14-build-test-extend.md#measure-the-size)
has the figures. The tests compile and measure that firmware, but nothing in this repository has
run on a physical board.

## Know the limits

The compiler on your computer reads a small markup language: elements, attributes in single or
double quotes, text, and comments. It doesn't read DTDs or namespaces. It checks that end tags
match. It also fixes these limits, which no switch changes:

- The text inside one element keeps 255 bytes, and the rest is dropped.
- A style rule has at most 8 declarations. A selector holds at most 23 bytes, a property name 13,
  and a value 23, and a longer rule or declaration is skipped. For one element, the compiler applies
  at most 8 matching class rules and 8 matching tag rules, and it keeps the later ones.
- A `<grid>` has at most 16 rows or columns.

The compiler's buffers have their own limits on the length of a tag, the number of attributes, and
the depth of nesting. The [Runtime guide](../RUNTIME.md#limits) lists their switches. The device
has no limits of the compiler.

The runtime keeps a few buffers at fixed sizes. The following table lists the defaults, which you
can change when you build:

| Limit | Default | Switch |
|---|---|---|
| Page name | 23 bytes | `MUI_MAX_PAGE_NAME` |
| Pages that `mui_rt_back()` can return to | 4 | `MUI_MAX_BACK` |

The following points are about what is tested, not about sizes:

- The tests load screens on a PC, for every pixel format. They include a mutation fuzzer that
  loads thousands of damaged screens under the sanitizers.
- Firmware with the runtime is compiled and measured for Cortex-M0 and Cortex-M0+. It has not run
  on a physical board.
- The runtime starts no threads. Loading, handlers, and scripts all run in the main context, in
  your calls to the loader, to `mui_tick()`, and to the input functions.

## What to remember

- You make a screen in Studio, and the compiler on your computer turns it into operations. The device
  loads only compiled screens, with `mui_rt_load_screen()` or from a bundle.
- Each element becomes one ordinary core widget, and the firmware has only the widgets
  that you turned on.
- A load either returns the screen or removes everything that it built and reports the status and
  the element.
- The screen names its handlers, fonts, and images. The bundle has the fonts and the images. Your
  code supplies the handlers that aren't in a script.
- An attribute beats a class rule, a class rule beats a tag rule, and a `theme` on `<mui>` sets the
  style of the whole display until another screen names one.

Next, [The script language](08-script-language.md) explains `muis`, the language that gives a
screen its behavior.
