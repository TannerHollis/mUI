# Study: a smaller screen loader

This study asks how small the runtime's screen loader can get if Studio does
all the work that it can do ahead of time. It follows one priority: screens live
in external memory, so their size is nearly free, and the device code must be
small. The runtime has since taken format 2: see [Status](#status).

- Date: 2026-12-18
- Commit: `36d27f2`
- Compiler: GCC 13.3.1 (`arm-none-eabi-gcc`), `-mcpu=cortex-m0plus -mthumb -Os
  -ffunction-sections -fdata-sections`, linked with `--gc-sections`, newlib-nano
- Prototype: `rt/prototype/loader/` in commit `a207c04`. It measured the old
  loader against the new one, so it was removed with the old loader.

To reproduce the sizes, check out `a207c04` and run one command from the root of
the repository:

```powershell
python rt/prototype/loader/measure.py --gcc-prefix PATH/arm-none-eabi-
```

## Status

The user chose both steps, and both are built, with the rule of
[static memory](#design-rule-static-memory) on top. The rest of this page is the
study as it was written, before either step.

The firmware was `tests/arm_sc`, which `tests/arm_rt` has replaced since, with
input and more of the library linked, so its sizes don't compare with this table.

| Stage | `tests/arm_sc` flash | RAM |
| --- | --- | --- |
| Before the study | 48,474 B | 3,644 B |
| Step 1: `flex` and `grid` link only when you register their tags, and the loader doesn't copy script text | 46,426 B | 3,644 B |
| Step 2: format 2, the operations of [the compiled screen](SCREEN_BUNDLE_DESIGN.md#the-compiled-screen) | 42,414 B | 3,640 B |
| Static memory: the loader reads in place or through a fixed window | 42,622 B | 3,644 B |
| Static memory: the pool, no `malloc()`, and one page at a time | 42,220 B | 3,248 B |

The RAM column is static RAM. It leaves out the memory that the library takes
while it runs: the heap before the pool, and the pool after it. The test
firmware's pool is 4 KB.

Step 2 saved 4,012 B. The study estimated about 41,800 B for this firmware, and
the build is 614 B above that: the prototype left out templates, lists, and error
details, which the built loader has. The device has one loader. The old attribute loader, the
style-sheet parser, and the color names left the firmware, and the compiler
(`rt/tools/mui_screen_write.c`) does that work on your computer. A host program
loaded 51 screens with the old and the new runtime: every example, every test
screen of Studio, and cases for each tag and attribute. The trees and the
pixels are the same.

## Design rule: static memory

RAM on the target microcontrollers is small, so the runtime is static except
for the screen.

- **Everything is a resource.** Screens, scripts, fonts, images, and data come
  from the bundle. The loader reads a resource in place from memory that the
  processor maps, or streams it from storage through a fixed buffer. It never
  copies a whole resource, such as a script's text or an image, into RAM.
- **Each large block is your buffer or allocated, as you choose.** The screen (the
  element tree and its state: ids, handlers, styles, kept text, list rows, and
  widget buffers), the image rows, the display's band buffers, the storage
  buffer, and the script memory each take your buffer or your allocator; see
  [Memory](RUNTIME.md#memory).
- **Everything else is fixed or yours.** The loader, the engine, timers, pages,
  animations, and style tables are fixed arrays, sized by their macros.
- **Running out is an error, not a crash.** The allocation fails,
  `MUI_ERR_NO_MEMORY` goes to the error handler, and the load fails with
  `MUI_RT_E_MEMORY` and gives back all that it took.
- **The firmware links no `malloc()`** unless you give it as `alloc`.

How it's built:

| Part | Memory |
| --- | --- |
| The loader | Stack only, freed when the load ends: a window of `MUI_RT_WINDOW` (288) bytes, frames of 12 B for `MUI_RT_DEPTH_MAX` (16) levels, and about 64 B of locals. That is about 550 B. A screen in mapped memory doesn't use the window. |
| A page change | Unloads the old page, then loads the new one, so the screen's memory holds one page at a time. |
| The screen's buffer | First fit, with a header of 4 B on each block (8 B on a 64-bit host). It merges free neighbors, so a page that loads and unloads leaves the block as it was. `mui_mem_peak()` gives the peak. |

Measured on `tests/arm_sc`: the window costs 208 B of flash and 4 B of RAM. A
static block in place of `malloc()` saves 466 B of flash and 396 B of RAM, because the
C library's allocator and its `stdio` tables leave the link. Swapping pages one
at a time costs 64 B of flash. With link-time optimization, the firmware is
36,592 B of flash and 3,156 B of RAM. For each user of
RAM, static or per screen, see
[Size breakdown](RUNTIME_SIZE_BREAKDOWN.md#ram).

Still allocating, outside the runtime: the core's image drawing takes a row
buffer, and a palette copy, from the allocator while it draws a scaled or
compressed image. The core team owns that code.

## Results

- **Measured:** on a screen of panels, labels, and buttons, with ids, handlers,
  styles, flags, fonts, touch, opacity, a theme, and child placement, today's loader
  costs 9,108 B of flash more than building the same tree with direct calls. The
  prototype costs 1,828 B. Both build the same tree: the host check finds no
  difference.
- **2,212 B of that difference is a fix that needs no new format.** Today's loader
  links the `flex` and `grid` widgets into every firmware, even one that registers
  no `row`, `column`, or `grid` tag, because `apply_common()` calls `mui_is_flex()`,
  `mui_flex_item()`, `mui_is_grid()`, and `mui_grid_place_span()`. The scripted
  test firmware, `tests/arm_sc`, carries 1,636 B of them.
- **Like for like, the new format saves 5,068 B** (6,896 B against 1,828 B), or
  73 % of the loader.
- **RAM during a load drops from about 1.6 kB to 0.25 kB.** Today a load takes
  536 B of heap for its state and 1,064 B of stack in `screen_read()`, and it copies
  each `<script>`'s source text to the heap, up to 8 KB, which the engine then
  ignores. The prototype uses 248 B of stack and no heap of its own. The elements,
  styles, ids, and handlers take the same heap in both.
- **Estimate for the full scripted build:** `tests/arm_sc` would go from 48,474 B to
  about 41,800 B. A firmware with every tag would save about 1.5 to 2 kB more,
  from smaller tag constructors.
- **Recommendation: go**, in two steps. See [Recommendation](#recommendation).

## What today's loader does and costs

The sizes are from `tests/arm_sc` at `36d27f2` (`nm --print-size`), except the tag
constructors, which are from all tags.

| Part | What it does | Flash (B) |
| --- | --- | --- |
| `screen_read()` | Reads the records of a `MUV1` screen, checks the CRC and the needs mask, and runs what the compiler inlines into it: `on_start()`, `apply_common()`, `apply_style()`, `attach_handlers()`, the `<style>` sheet parser, `merge_rules()`, and the script text collector | 3,656 |
| Attribute readers | `mui_rt_attr()`, its `_int`, `_u8`, `_range`, `_bool`, and `_color` forms, `mui_rt_parse_color()`, `dimension()`, `parse_int()`, and the color names: every attribute is found by name and parsed from text | about 700 |
| `flex` and `grid` | Linked by `apply_common()` for child placement, whatever tags you register | 1,636 |
| Tag constructors | `create_*()` of each tag reads its attributes by name. For all tags: 2,924 of code and about 600 of names | 568 for `mui`, `label`, and `button` |
| Documents | `load_begin()`, `load_end()`, `mui_rt_unload()`, ids, `mui_rt_keep()`, `mui_rt_own()` | about 800 |
| Templates | `mui_rt_add()`, `mui_rt_part()`, `mui_rt_copy_of()`, and id prefixes | about 750 |
| Handlers | `trampoline()`, the table dispatcher, `mui_rt_on()` | about 550 |
| Lists | `mui_rt_take_items()`, `mui_rt_set_items()` | 280 |
| Bundle | `mui_bundle_open()`, its CRC check, the hash, the sorted lookup | 841 |
| Pages | `mui_rt_navigate()`, `mui_rt_back()`, `mui_rt_poll()`, `load_page()`, `show()`, and 170 B of RAM for page names | 637 |

The first three rows are what a new format removes. The rest stays, smaller where
names become numbers.

The breakdown that this study started from said that `mui_rt.c` holds 2.5 kB of
constants. That was wrong: the size tool counted merged strings twice. `mui_rt.c`
holds 216 B of constants, and the strings of all files take 1,656 B together.
[The size breakdown](RUNTIME_SIZE_BREAKDOWN.md) is corrected in the same commit as
this study.

## What Studio resolves

In both formats, Studio does what the device does today:

- **Tags become numbers.** A tag that the target doesn't register is a build error
  in Studio. The device checks only that the slot isn't empty.
- **Attributes become typed fields,** in an order that each tag's schema sets. No
  names, no text to parse, and no range checks: Studio clamps.
- **Classes and `<style>` rules become each element's own style.** The device has no
  style sheet parser and no rule matching.
- **Styles become fields to copy.** Studio decides that a panel's `bg` is the panel
  color and a button's `color` is also its `surface`, so the device asks no
  `mui_is_panel()` or `mui_is_button()`.
- **Style inheritance is followed down the tree.** Today an element with a style
  and an inherited border gets its own text color as its border color. Studio
  computes the same value. The host check caught this rule.
- **Percent sizes become pixels,** against the parent's design size.
- **Text is trimmed,** and whitespace collapsed.
- **Script text is left out.** The bundle holds the compiled script already.
- **The screen's needs are a mask in the head,** as today.

The device still does what needs the target: it creates widgets, sizes text to
the font (`fit()`), finds fonts by name through the resolver, keeps ids and
handler names, and checks memory.

## Two formats

Both have a 16-byte head: `MUV2`, the format, 3 bytes of needs, the size, and 4
reserved bytes. Neither has a CRC: a bundle checks its table already, and a screen
on its own can keep the head's 4 reserved bytes for one.

### Format 1: one record per element

```
u16 length, u8 tag, u8 up, u16 flags, i16 x, y, w, h,
the tag's arguments, then the parts that the flags name:
style, id, handlers, touch, opacity, font, place
```

`up` says how many open elements close before this one, so a record also says
where it sits in the tree. The flags say which of `x`, `y`, `w`, and `h` apply, so
an element that sizes itself to its text keeps that size.

### Format 2: a stream of operations

```
u8 code, u8 length, data
```

An element is `NEW` (its tag and arguments), its parts (`RECT`, `FLAGS`, `STYLE`,
`ID`, `HANDLERS`, `TOUCH`, `OPACITY`, `FONT`, `PLACE`), its children, and `END`.
An element only pays for the parts that it has.

### Measured

| Build | Flash (B) | RAM (B) | Over the floor (B) | Screen (B) | Loader (B) |
| --- | --- | --- | --- | --- | --- |
| Floor: direct calls to the core library | 16,918 | 1,780 | 0 | 0 | 0 |
| Today: `mui_rt_load_screen()` | 26,458 | 1,560 | 9,540 | 432 | 9,108 |
| Today, without `flex` and `grid` | 24,246 | 1,560 | 7,328 | 432 | 6,896 |
| Today, also without classes, theme, percent, and extra properties | 22,362 | 1,560 | 5,444 | 432 | 5,012 |
| Prototype, format 1 | 19,046 | 1,540 | 2,128 | 256 | 1,872 |
| Prototype, format 2 | 19,019 | 1,540 | 2,101 | 273 | 1,828 |
| Prototype, format 2, without theme | 18,551 | 1,540 | 1,633 | 273 | 1,360 |

"Loader" is the flash over the floor less the screen, which a product keeps in
external memory. The floor's RAM is higher because it keeps its styles in static
arrays, not on the heap.

The two formats cost the same on the device: 44 B apart. Format 2 is the better
choice, for three reasons:

- A new feature is a new operation, and each operation is one `case` behind its
  own switch, so `MUI_CFG_OPACITY=0` removes `OPACITY` and nothing else.
- An unknown operation is an error, so an old firmware refuses a newer screen
  instead of misreading it.
- A record of format 1 must change its head when a feature needs a flag bit.

### How each feature fits

| Feature | In the new format |
| --- | --- |
| Templates | A template is a screen of the same format. `mui_rt_add()` loads it under a parent with a copy number, as today, and the id prefixes stay. |
| Styles and classes | `STYLE`: a mask, and the fields that it names, already resolved. Classes leave the device. |
| Per-child layout | `PLACE`: bytes that the parent's tag reads, through a `place` function in the tag. Only the containers that you register are linked. |
| Handlers | `HANDLERS`: three names, as today, so `mui_rt_set_handlers()` and the script engine work unchanged. |
| `goto` and `back` | `HANDLERS` with the built-in names `@goto:page` and `@back`, as today. With page numbers, `@goto` would carry a number. |
| Ids | `ID`: the name, as today, because scripts and `mui_rt_find()` use names. |
| `bind` | No change: it is a statement of the script, and it uses `mui_rt_watch()` when the script runs. |
| `persist` | No change: it is a variable of the script. |
| Screen needs | The same 3 bytes in the head, and the same check. |
| Scripts | No text on the device. Today's `engine_run()` ignores the text already. |
| Lists (`items`) | A tag argument: the rows, already split. |
| Fonts | `FONT`: the name, for the resolver, as today. A font number is possible later. |
| Text that sizes the widget | The tag's constructor calls `fit()`; `RECT` then sets only the sizes that the screen fixes. |
| Your own tags | A tag gives its constructor and, for a container, its `place` function. Studio needs a schema entry for its arguments. |

## The prototype

The prototype was in `rt/prototype/loader/`, in commit `a207c04`:

| File | What it is |
| --- | --- |
| `proto_loader.c`, `proto_loader.h` | The loader, both formats (`PROTO_FORMAT`), and the tags `mui`, `panel`, `label`, `button`, and `row` |
| `screens.py` | The part of Studio that the prototype needs: one screen, written as `MUV1` and as both new formats |
| `firmware.c` | The firmware that `measure.py` builds three ways: direct calls, today's loader, and the prototype |
| `check.c` | A host program that loads the screen with both loaders, and compares classes, rectangles, flags, styles, callbacks, clicks, and ids |
| `measure.py` | Builds the firmwares for a Cortex-M0+, and prints the table above |

It covers the attributes of `apply_common()` and `apply_style()`: `x`, `y`, `w`, and
`h`; `hidden` and `disabled`; `touch`; `opacity`; `font`; `id`; `onclick`, `onchange`,
and `onsubmit`; `bg`, `color`, `radius`, `border`, `border-color`, and `shadow`; flex
placement; and `theme`. It leaves out templates, pages, `<script>`, lists, and error
details: those keep today's code, which is not in the measured difference.

The host check passes for both formats. To run it, build `check.c` with the core
library, the runtime, `proto_loader.c`, and the `screen.h` that
`python rt/prototype/loader/screens.py OUT` writes:

```powershell
python rt/prototype/loader/screens.py out/proto
cl /O1 /Iinclude /Irt/include /Irt/prototype/loader /Iout/proto /DPROTO_FORMAT=2 src/*.c src/widgets/*.c rt/src/mui_rt.c rt/src/mui_rt_tags.c rt/src/mui_rt_widgets.c rt/src/mui_rt_target.c rt/src/mui_rt_props.c rt/src/mui_rt_bundle.c rt/src/mui_rt_nav.c rt/src/mui_rt_assets.c rt/src/mui_rt_script.c rt/prototype/loader/proto_loader.c rt/prototype/loader/check.c
```

It prints `format 2: 0 differences`. It doesn't compare what a widget keeps
inside itself, such as a panel's own color or a label's alignment.

## Extrapolation

- **More tags.** Today's constructors for all tags are 2,924 B of code and about
  600 B of attribute names. A typed constructor reads a byte where today's calls
  `mui_rt_attr_u8(a, "name", ...)`, so it is smaller. At 60 to 75 % of today's
  code and no names, a firmware with every tag saves 1.5 to 2 kB more. This is an
  estimate: only the four tags of the prototype are measured. Each tag's
  `member()` function, for scripts, stays as it is.
- **The full scripted build.** `tests/arm_sc` registers `mui`, `label`, and
  `button`, and links `flex` and `grid` through `apply_common()`. It would lose the
  measured 5.1 kB and the 1.6 kB of `flex` and `grid`: from 48,474 B to about
  41,800 B. Templates, handlers, `mui_rt_on()`, and lists stay. This is an estimate:
  the prototype has no script engine.
- **Pages, the bundle, and navigation.** These are 1.5 kB of flash and 170 B of
  RAM, and mostly binary already: the bundle finds an entry by a hash, with a
  sorted table. Page numbers instead of names would remove the name copies and
  the hash: about 0.2 to 0.4 kB of flash and 140 B of RAM, if scripts also
  compile `navigate("name")` to a number. The firmware's own calls, such as
  `mui_rt_navigate("home")`, need the names, so a firmware that calls them keeps
  the hash. This is an estimate, and it is worth doing only in the same version
  change.

The breakdown's `MUI_RT_PAGES` row (6.7 kB) is not the cost of pages. In
`tests/arm_all`, turning it off removes the firmware's only call that loads a
screen, so the linker drops the whole loader and every tag. The breakdown now
says so.

## What changes

### What moves to Studio and the C export

- The screen writer, `rt/tools/mui_screen_write.c`, becomes the resolver: tag
  numbers, typed arguments from the schema (`rt/tools/mui_rt_schema.c`), classes,
  style inheritance, percent sizes, and text trimming. Studio, `sim/`, the
  `mui_screen` tool, and the bundle writer all call it, so they all change
  together.
- Studio reports what the device reported: an unknown tag, a bad attribute, a
  feature that the target leaves out.
- The C export (`mui_sc_emit.c` and Studio's export) builds widgets with direct
  calls already, so it doesn't change. It could use the resolver's model.

### What tests change

- `test_rt_screen`, `test_rt_theme`, and `test_rt_feature` load screens with
  `mui_rt_load_screen()`. They keep their markup, which the host compiles first.
- `test_bundle`, `test_rt_assets`, `test_rt_examples`, and `test_rt_sc` build
  bundles. They need the new bundle version.
- The size tests (`size_muis*`, `switches_*`) and the firmwares `tests/arm_sc` and
  `tests/arm_all` need new embedded bundles and new budgets.
- New: an equivalence test, like `check.c`, that loads every test and example
  screen with the old and the new loader while both exist, and compares the
  trees.

### What breaks

- **Old screens and bundles.** The screen head becomes `MUV2`, and the bundle
  version goes from 3 to 4. A new firmware refuses an old screen with
  `MUI_RT_E_READ`, and an old bundle at `mui_bundle_open()`. You rebuild the bundle
  in Studio.
- **Your own tags.** `mui_rt_tag_t` changes: `create()` reads typed arguments, not
  `mui_rt_attrs_t`. A tag of your own needs a new constructor and a schema entry.
- **`mui_rt_attr()` and its forms** leave the device API.
- **Load errors** say less: the device reports memory, an empty tag slot, and a
  wrong head. Studio reports the rest, before the device sees the screen.
- **A firmware that changes the theme before a load** gets styles that Studio
  computed for the screen's own theme. An option keeps today's behavior: a style
  bit that says "border color is the text color", which the device applies, for
  about 8 B.
- **Percent sizes in a parent whose size changes at run time,** such as a flex
  container that sizes itself, become fixed pixels. A `PERCENT` operation can keep
  today's behavior, behind `MUI_RT_PERCENT`, for about 100 B.

### Migration

1. Bump the screen head to `MUV2` and the bundle version to 4.
2. Add the new loader next to the old one, behind a switch, with the equivalence
   test.
3. Move Studio, `sim/`, the tools, the tests, and the examples to the new format.
4. Delete the old loader, the attribute readers, and `MUI_RT_STYLE_ATTRS`'s and
   `MUI_RT_CLASSES`'s device code. The switches stay for Studio, which then
   refuses a screen that uses a feature that the target leaves out.

## Effort and risk

| Step | Who | Days |
| --- | --- | --- |
| Stop linking `flex` and `grid` through `apply_common()` (a `place` hook in the tag), and stop copying `<script>` text on the device | Runtime | 1 |
| The resolver in `mui_screen_write.c`: schema arguments, classes, inheritance, percent, text | Runtime | 3 to 4 |
| The device loader, with templates, scripts, lists, and errors | Runtime | 2 |
| 30 tags: typed constructors and their schema layouts | Runtime | 3 |
| Bundle version, page numbers (optional) | Runtime | 1 to 2 |
| Tests, the equivalence test, the size budgets | Runtime | 2 to 3 |
| Studio: build with the new resolver, report its errors | Studio | 1 to 2 |
| Docs: runtime, screen format, guide | Runtime and core | 1 |
| **Total** | | **14 to 18** |

Risk is medium:

- **Behavior drift.** Studio must copy rules that the device applies today, such as
  the border color. The equivalence test over every screen finds the ones that it
  misses, as the host check found the border color.
- **Your own tags break.** Any product with its own tags must port them.
- **Low risk on the device side.** The prototype is short, it builds the same tree,
  and it needs no new core API.

## Recommendation

Go, in two steps:

1. **Now, with no format change:** route child placement through the parent's
   tag, so that `flex` and `grid` are linked only when you register them (2.2 kB in
   the measured firmware, 1.6 kB in `tests/arm_sc`), and stop copying `<script>` text
   on the device (up to 8 KB of heap during a load). One day, and no screen or
   bundle changes.
2. **Then the new format, format 2 (operations):** 5.1 kB measured on the loader,
   1.5 to 2 kB more estimated for a firmware with every tag, and about 1.35 kB less
   RAM during a load. 14 to 18 days, mostly in the resolver, the tags, and the tests.
