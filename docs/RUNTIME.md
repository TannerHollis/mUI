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

## Limits

- The parser reads a subset of XML: no DTDs and no namespaces. Its buffers
  have fixed sizes that you set with `MG_XML_BUF_MAX`, `MG_XML_ATTR_MAX`,
  `MG_XML_DEPTH_MAX`, and `MG_XML_TEXT_MAX`.
- The tests include a mutation fuzzer that loads thousands of damaged
  documents under the sanitizers.
- Script support is not in yet. A document can't embed code, but the dispatch
  hook is the place where it will connect.
