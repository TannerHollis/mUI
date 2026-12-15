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
`textfield`, and `image`. Each tag has more attributes, such as `min` and `max`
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
  <script type="javascript"><![CDATA[
    let count = 0;
    let on_ok = function(id, event) {
      count = count + 1;
      set("title", "text", "Clicked " + str(count));
    };
  ]]></script>
</mgui>
```

The runtime collects the scripts while it parses and runs them in order after
the whole document has loaded, so a script can use any element, wherever it
sits. A script that fails doesn't stop the others or the document. The load
still succeeds, and `error.status` is `MG_RT_E_SCRIPT`.

The runtime doesn't know any language itself. It hands each script to a script
engine that you register with `mg_rt_set_script_engine()`. The engine that the
library provides is [Elk](https://github.com/cesanta/elk), a very small subset
of JavaScript. A firmware with the runtime, two tags, and Elk links to about
74 KB of flash and 6 KB of RAM on a Cortex-M0+. Elk keeps all
of its data in one block of memory that you give it, and 4 KB runs small pages.

### The script functions

An element has no object in a script. You name it with its `id`.

| Function | Does |
|---|---|
| `get(id, property)` | Returns a property of an element. |
| `set(id, property, value)` | Sets a property. |
| `str(value)` | Converts a number to text, so you can add it to a string. |
| `after(ms, "handler")` | Calls a function once after a delay. Returns a timer id. |
| `every(ms, "handler")` | Calls a function again and again. Returns a timer id. |
| `cancel(timer)` | Stops a timer. |
| `animate(id, property, to, ms, ease)` | Animates `x`, `y`, `w`, `h`, or `opacity`. `ease` is optional: `"linear"`, `"in"`, `"out"`, `"inout"`, `"overshoot"`, or `"bounce"`. |
| `call(name, argument)` | Calls a function in your C code, and returns its number. |
| `log(text)` | Sends text to the firmware's log. |
| `CLICK`, `CHANGE`, `SUBMIT` | The event numbers that a handler receives. |

The properties are `text` (label, button, text field), `x`, `y`, `w`, `h`,
`hidden`, `enabled`, `opacity`, `checked` (checkbox, toggle), and `value`
(slider, progress bar). A property that an element lacks is an error.

A handler is a function in the script's namespace that takes the element's `id`
and the event number. An error in a script or a handler is reported through
`mg_rt_elk_last_error()` and doesn't stop the program.

Elk is a small language. It has no arrays, closures, `while`, `var`, or
`function name() {}` declarations. Write `let name = function() {};`, loop with
`for`, and compare with `===`. It doesn't add a number to a string, so use
`str()`. See [the Elk README](../third_party/elk/README.md) for the full list.

### Build with Elk

Elk is a git submodule in `third_party/elk`. It is licensed under AGPLv3 or
under a commercial license from Cesanta. The rest of the library doesn't
depend on it, so the license applies only if you build the binding.

1. Get the submodule: `git submodule update --init third_party/elk`.
2. Configure CMake with `-DMGUI_RT_ELK=ON`. This builds the `mgui_rt_elk_*`
   targets and the `rt_elk` test. In your own build, compile `rt/elk/mg_rt_elk.c`
   and `third_party/elk/elk.c`.
3. In your firmware, call `mg_rt_elk_init()` with a block of memory, and
   register your tags as usual:

```c
static char memory[4096];
int main(void)
{
    /* ... mg_init(), mg_rt_register() ... */
    mg_rt_elk_init(memory, sizeof memory);
    mg_rt_load_asset(mg_screen(), &page, page_size, &error);
}
```

Scripts and handlers run on the thread that calls `mg_rt_load()` or the input
functions. Don't call into Elk from an interrupt.

### Timers, native functions, and the log

Elk has no closures, so a timer names the function that it calls. Call
`mg_rt_tick()` once per loop with the milliseconds since the last call, next to
`mg_tick()`. The runtime stops every timer when the last document unloads.

```c
static int32_t set_backlight(const char *level) { return backlight_set(atoi(level)); }
static const mg_rt_native_t native_backlight = { "backlight", set_backlight };
static const mg_rt_native_t *const natives[] = { &native_backlight };

mg_rt_set_natives(natives, 1);
mg_rt_set_log(uart_puts);               /* Optional. Script errors go here too. */
```

```js
let blink = function() { set("led", "hidden", !get("led", "hidden")); };
every(500, "blink");
call("backlight", 80);
```

Make each native a separate `const`, so the linker removes the ones that you
don't list. A native takes one string, and a number arrives as its text.
Turn the timers off with `MG_RT_TIMERS`.

### Add another engine

To use a different language, fill in a `mg_rt_script_engine_t` with `run` and
`unload`, and `call` (for timers), register it with `mg_rt_set_script_engine()`, and call
`mg_rt_set_dispatch()` to receive events. The functions `mg_rt_find_any()`,
`mg_rt_id()`, and `mg_rt_prop_get()` and its siblings give your binding access
to the elements without knowing the widgets.

## Limits

- The parser reads a subset of XML: no DTDs and no namespaces. Its buffers
  have fixed sizes that you set with `MG_XML_BUF_MAX`, `MG_XML_ATTR_MAX`,
  `MG_XML_DEPTH_MAX`, and `MG_XML_TEXT_MAX`.
- The tests include a mutation fuzzer that loads thousands of damaged
  documents under the sanitizers.
- Scripts run on the thread that drives the UI, and timers run from `mg_rt_tick()`.
  There are no threads.
