# Choose what the firmware includes

You, the firmware developer, decide what the runtime includes, not the screens. You
set the switches, and every widget of your build has its tag. If a screen or a script
needs something that you left out, that is an error: at build time if a tool checks it,
and at load time if not.

To make a configuration file, and for the list of every switch with what it saves, see
[Choose your features](guide/11-choose-your-features.md) in the guide. This page is the
reference behind it. It covers the errors, the tools that check a screen, the tables
that a tool such as mUI Studio reads, the limits, and the presets.

## What happens when something is missing

| A document needs | The firmware leaves out | The result |
| --- | --- | --- |
| A tag, such as `<chart>` | Its widget, with `MUI_USE_CHART=0` | `mui_rt_load_screen()` returns `NULL`, with `MUI_RT_E_TAG` and the tag's number in `error.tag`. |
| An attribute that a switch controls, such as `shadow` | `MUI_USE_SHADOW`, and the others in [Switches](#switches) | `mui_rt_load_screen()` returns `NULL`, with `MUI_RT_E_FEATURE` and the name of the switch in `error.tag`. |
| A script feature, such as `after()` or `animate()` | `MUI_USE_TIMERS`, `MUI_USE_ANIM`, and the others in [Switches](#switches) | `mui_rt_begin()` returns false, and the log names the switch. |
| `float` | `MUI_USE_FLOAT` | `mui_rt_begin()` returns false, and the log says why. |

If you start the scripts yourself, `mui_rt_sc_start()` returns `MUI_SC_E_FEATURE`, or
`MUI_SC_E_FLOAT` for `float`.

A compiled screen records what it uses in bytes 5 to 7 of its header. The loader checks
them before it builds anything, so a refused screen leaves no half-built tree. A script
image records what it needs in bytes 5 and 38 of its header, the low byte first, and
the engine checks them before the scripts run. A screen or an image in another format is
refused too, so compile them again when you update the runtime.

## Let a tool choose the switches

`mui_screen --conf` writes a configuration header with what your files use:

```powershell
mui_screen --conf mui_conf.h ui.bin
```

A file is a bundle in one file, a compiled screen, a script image, or a screen in
markup. Give a bundle if you have one: only compiled scripts say which parts of the
language they use. The tool prints what it read and the memory that it needs, for
example:

```text
mui_conf.h: 1 screens, 1 scripts
scripts need 8 bytes: mui_rt_app_t.script
```

For a bundle with images, it also prints the bytes for `mui_config_t.memory.images`.
That is for images at their own size. A scaled image needs one more row, at its scaled
width.

The header starts with `MUI_USE_ALL 0` and has two lists:

- **What your screens and scripts use.** It includes `MUI_USE_PAGES`, which
  `mui_rt_begin()` needs.
- **What the tool can't tell**, such as `MUI_USE_FLICK`. These are on, and each is in
  an `#ifndef`, so you can set it to 0 first.

The tool doesn't see your C code. To add your own choices, include the generated header
at the end of one of your own, as
[Let a tool choose](guide/11-choose-your-features.md#let-a-tool-choose) shows. The tool
overwrites only a file that it made. It exits with 1 if it can't read a file or write
the header, and with 2 if arguments are missing.

### Call it from your own tool

A tool in C calls the same functions, from `mui/mui_bundle.h`:

```c
mui_bundle_uses_t uses = { 0 };
char error[96];
if (!mui_bundle_uses(&uses, bundle, bundle_size, 0, error)) { /* `error` says why */ }
char *header = mui_bundle_conf(&uses);      /* the text, or NULL if memory runs out */
/* uses.script_memory and uses.image_memory are the bytes to give */
free(header);
```

Call `mui_bundle_uses()` once for each file. The fourth argument is the `script_extra`
of your `mui_rt_app_t`, or 0. The functions are in `rt/tools/mui_bundle_uses.c`, which
needs `rt/tools/mui_rt_target_tables.c`, `rt/tools/mui_screen_write.c`,
`rt/tools/mui_xml.c`, and `rt/src/mui_sc_vm.c`.

## Check screens and scripts against a firmware

Give the screen compiler a *profile* of the firmware, and it refuses what that
firmware would refuse, at the first element that needs it, with its line. The rule is
the same in Studio, in a build script, and in `mui_screen`.

```powershell
mui_screen --preset Standard --off "MUI_USE_GRID" --limit MUI_MAX_TABS=4 home.screen home.bin
```

It prints, for example, ``home.screen: line 13: <button>: the firmware is built with `MUI_USE_PAGES=0` ``,
and exits with 1. A name that isn't in the tables exits with 2.

In C:

```c
static const mui_bundle_limit_t limits[] = { { "MUI_MAX_TABS", 4 } };
const mui_bundle_profile_t profile = { preset->off, limits, 1 };   /* or your own list of switches */
char error[96];
if (!mui_bundle_set_profile(&profile, error)) { /* a name that isn't in the tables */ }
/* then mui_bundle_compile_screen() as before, and for scripts: */
in.without = mui_bundle_profile_without();
```

`off` is a list of switches separated by spaces, such as the `off` of a preset. The
compiler adds each switch that needs one that is off. A limit that you leave out has its
default. `mui_bundle_set_profile(NULL, error)` turns the checks off.

| Rule | The compiler refuses | Error, after `line N: ` |
| --- | --- | --- |
| A tag that is off | The element, also a `<tab>` without `MUI_USE_TABVIEW` | ``<chart>: the firmware is built with `MUI_USE_CHART=0` `` |
| An attribute that a switch controls | The first element that uses it | ``<panel>: the firmware is built with `MUI_USE_SHADOW=0` `` |
| The attribute of a child of `row`, `column`, or `grid` | `grow`, `margin`, `self`, `row`, `col`, `cell`, and the spans | ``<panel>: the firmware is built with `MUI_USE_FLEX=0` `` |
| A script | `<script>` without `MUI_USE_SCRIPTS` | ``<script>: the firmware is built with `MUI_USE_SCRIPTS=0` `` |
| `MUI_MAX_TABS` | A tab past it | `<tabview> has 7 tabs: the firmware allows 6 (MUI_MAX_TABS)` |
| `MUI_MAX_CHART_SERIES` | A chart with more series | `<chart> has 4 series: the firmware allows 3 (...)` |
| `MUI_MAX_GRID` | A grid with more rows or columns | `<grid> has 9 tracks: the firmware allows 8 (...)` |
| `MUI_MAX_DEPTH` | An element nested deeper | `<panel> has 17 levels: the firmware allows 16 (...)` |
| `MUI_MAX_WINDOW` | An element whose strings need more bytes. Set it if the screens are in external storage. | `<label> has 300 bytes of strings: ...` |
| `MUI_MAX_SCRIPT_ID` | An `id` that a script can't find | `<label> has 40 bytes of id: ...` |

The other limits depend on what runs, not on the screen, so the compiler takes them and
checks nothing.

For scripts, `mui_bundle_profile_without()` gives the bits of the switches that are off,
for the `without` field of `mui_sc_input_t`. A script that uses one is then an error at
the first use, for example: ``this firmware leaves this out: it is built with `MUI_USE_STRINGS=0` ``.
To make the mask yourself, combine the `script` fields of the switch rows with `|`.

## Read the tables

`mui_rt_target.h` declares four tables of plain data. They have no dependencies, so
a C or C++ program can compile `rt/tools/mui_rt_target_tables.c` into its own build.

```c
unsigned count;
const mui_rt_target_tag_t *tags = mui_rt_target_tags(&count);
const mui_rt_target_switch_t *switches = mui_rt_target_switches(&count);
const mui_rt_target_limit_t *limits = mui_rt_target_limits(&count);
const mui_rt_target_preset_t *presets = mui_rt_target_presets(&count);
```

You can call each function from any context:

| Function | What it does |
| --- | --- |
| `mui_rt_target_tags()` | Returns the tags, with the switch that builds each widget, the switches that it needs, the flash that it costs, and the need bits of the attributes that its children get. |
| `mui_rt_target_switches()` | Returns the switches, with what each needs, enables, and saves, and its need bits for screens and scripts. |
| `mui_rt_target_limits()` | Returns the limits: the macro that sets each, or none for a value that the firmware gives at run time; its default; what happens past it; where a tool can check it; and the RAM that one more unit takes. See [Shrink the limits](#shrink-the-limits). |
| `mui_rt_target_presets()` | Returns the presets: the switches that each turns off, whether it has scripts, and the measured flash and RAM. See [Presets](#presets). |
| `mui_rt_have_mask()` | Returns the `MUI_RT_NEED_*` flags that this build of the runtime has. |
| `mui_rt_need_name()` | Returns the name of the switch for one `MUI_RT_NEED_*` bit, or `?` for a feature that is always there. |

To see what a compiled screen needs, read its bytes 5 to 7 as a little-endian number.
Each bit that is set is a `MUI_RT_NEED_*` flag.

The tables stay out of a firmware that doesn't call them: they are in a file of their
own for that reason. A test fails if a default in the limits table differs from its
header, or if a header has a limit that the table lacks.

The tags and the switches come from the table in `tools/gen_features.py`. To add one or
to change a text, edit that table and run the script. It also writes
`include/mui/mui_features.h` and the tables of the guide.

### Shrink the limits

Each limit is a fixed array, so it costs the same RAM whether a screen uses it or not.
On a small board, lower the limits that your project doesn't reach. The bytes are for a
Cortex-M0+:

| Limit | Default | Bytes each | Where |
| --- | --- | --- | --- |
| `MUI_MAX_CACHED_FONTS` | 2 | 68 | Static |
| `MUI_MAX_RLE_STOPS` | 2 | 80 | Static |
| `MUI_MAX_ANIMS` | 8 | 44 | Static |
| `MUI_MAX_TIMERS` | 8 | 36 | Static |
| `MUI_MAX_BACK` | 4 | 24 | Static |
| `MUI_MAX_DIRTY` | 4 | 16 | Static |
| `MUI_MAX_FONT_RANGES` | 4 | 16 | Static |
| `MUI_MAX_TIMER_NAME` | 24 | 8 | Static |
| `MUI_MAX_PAGE_NAME` | 24 | 6 | Static |
| `MUI_MAX_VALUES` | 48 | 4 | Static |
| `MUI_MAX_SCRIPT_ID` | 32 | 3 | Static. You can't change it: it is part of the script image. |
| `MUI_MAX_CALL_DEPTH` | 16 | 16 | Stack |
| `MUI_MAX_DEPTH` | 16 | 12 | Stack |
| `MUI_MAX_GRID` | 8 | 4 | Stack |
| `MUI_MAX_WINDOW` | 288 | 1 | Stack, for screens in external storage |
| `MUI_MAX_SCRIPT_TEXT` | 64 | 1 | Stack. You can't change it: it is part of the script image. |
| `MUI_MAX_TABS` | 6 | 8 | Memory, in each `tabview` |
| `MUI_MAX_ITEMS` | 32 | 4 | Memory, in each widget that a script gives rows |
| `MUI_MAX_CHART_SERIES` | 3 | 2 | Memory, in each `chart`, with RGB565 |

In the table that a tool reads, `each` has the bytes and `cost` has the place:

| `cost` | Where one more unit takes RAM |
| --- | --- |
| `MUI_RT_COST_STATIC` | Static RAM, always. |
| `MUI_RT_COST_STACK` | The stack, while a load, a layout, or a script call runs. |
| `MUI_RT_COST_MEMORY` | The screen's memory, in each element that uses it. |
| `MUI_RT_COST_NONE` | Nowhere on the board: a limit of the compiler, or a size that the firmware gives. |

`python rt/tools/size_matrix.py --gcc-prefix PATH/arm-none-eabi- limits` builds
the firmware with each static limit 8 higher, and fails if a cost differs from
the table. The stack and memory costs come from the sizes of the arrays.

## Tags

Every widget of the build has its tag, from `rt/src/mui_rt_tag_list.c`, so there is no
list to register. The guide lists the switch and the flash of each tag under
[Widgets](guide/11-choose-your-features.md#widgets).

- `<mui>` is always there.
- `<row>` and `<column>` share `MUI_USE_FLEX`, and `<tabview>` and `<tab>` share
  `MUI_USE_TABVIEW`.
- The flash of a tag includes the text and number members that it gives to scripts.
- The savings don't add up to the size of the firmware, because tags share code.

## Switches

The guide lists what each switch enables and the flash that it saves under
[Every widget and feature](guide/11-choose-your-features.md#every-widget-and-feature).
The following switches also save more than 100 bytes of static RAM:

| Switch | RAM saved |
| --- | --- |
| `MUI_USE_PAGES`, with everything that needs it | 1,048 |
| `MUI_USE_SCRIPTS`, with everything that needs it | 816 |
| `MUI_USE_ANIM` | 356 |
| `MUI_USE_TIMERS` | 292 |
| `MUI_USE_IMAGE`, with everything that needs it | 164 |
| `MUI_USE_IMG_RLE` | 164 |
| `MUI_USE_FONT_CACHE` | 156 |

A screen or a script can need these switches:

| Used in | Switch |
| --- | --- |
| `bg`, `color`, `radius`, `border`, `border-color`, and `theme` | `MUI_USE_STYLES` |
| `shadow` | `MUI_USE_SHADOW` |
| `opacity` | `MUI_USE_OPACITY` |
| `touch` | `MUI_USE_TOUCH_EXTRAS` |
| `goto` and `back` | `MUI_USE_PAGES` |
| `<script>` | `MUI_USE_SCRIPTS` |
| `after()`, `every()`, and `cancel()` | `MUI_USE_TIMERS` |
| `animate()` | `MUI_USE_ANIM` |
| `float` | `MUI_USE_FLOAT` |
| `print`, `format`, `parse_int()`, and the string functions | `MUI_USE_STRINGS` |
| `template()` | `MUI_USE_TEMPLATES` |
| `asset()` and the functions that read one | `MUI_USE_ASSETS` |

Ids, handlers, percent sizes, `bg="none"`, `bind`, arrays, lists, and `e->on()` are
always there.

## Dependencies

| Switch | Needs |
| --- | --- |
| `MUI_USE_COMBOBOX` | `MUI_USE_LISTBOX` |
| `MUI_USE_TABVIEW` | `MUI_USE_PANEL` |
| `MUI_USE_DIALOG` | `MUI_USE_LABEL` and `MUI_USE_BUTTON` |
| `MUI_USE_SHADOW` | `MUI_USE_STYLES` |
| `MUI_USE_IMG_FORMATS`, `MUI_USE_IMG_RLE`, `MUI_USE_IMG_SCALE`, `MUI_USE_IMG_NINE` | `MUI_USE_IMAGE` |
| `MUI_USE_SCRIPTS` | `MUI_USE_PAGES` |
| `MUI_USE_TIMERS`, `MUI_USE_FLOAT`, `MUI_USE_STRINGS`, `MUI_USE_TEMPLATES`, `MUI_USE_ASSETS` | `MUI_USE_SCRIPTS` |

You don't have to manage these. If you turn off a switch, what needs it turns off too.
If you turn on a switch, what it needs turns on too. The build stops with an error only
if you set a switch to 1 and something that it needs to 0.

## Presets

A preset is a named list of switches to turn off, with the size of the firmware
that it makes. Each list includes every switch that needs one that is off, so a tool
can apply it as it is.

| Preset | For | Scripts | Flash | RAM |
| --- | --- | --- | --- | --- |
| Minimal | Screens of labels, buttons, panels, images, rows, and simple controls, handled in C. No scripts, pages, or animation. | No | 23,053 | 568 |
| Standard | Most products: scripts with whole numbers, pages, and the common widgets. It leaves out `float`, shadows, nine-slice and scaled images, flick scrolling, and the arc, chart, keyboard, roller, scrollbar, spinner, textarea, and tooltip widgets. | Yes | 52,377 | 2,372 |
| Full | Every widget and feature. | Yes | 70,472 | 2,388 |

The sizes are bytes of `tests/arm_rt` for a Cortex-M0+ at `-Os`. RAM is static RAM. Add
the memory that you give: see [Memory](guide/12-memory.md) and
[The screen's memory](RUNTIME_SIZE_BREAKDOWN.md#the-screens-memory). To measure them
again after a change, run the next command and paste its rows into
`rt/tools/mui_rt_target_tables.c`:

```powershell
python rt/tools/size_matrix.py --gcc-prefix PATH/arm-none-eabi- presets --table
```

The command also fails if a list lacks a switch that needs one it turns off.

## Test the switches

`rt/tools/size_matrix.py` reads the tables and builds `tests/arm_rt` for a
Cortex-M0+ with `-Wall -Wextra -Werror`. It has three modes to test the switches:

```powershell
python rt/tools/size_matrix.py --gcc-prefix PATH/arm-none-eabi- singles
python rt/tools/size_matrix.py --gcc-prefix PATH/arm-none-eabi- all-off
python rt/tools/size_matrix.py --gcc-prefix PATH/arm-none-eabi- random --count 24 --seed 1
```

`singles` turns off each tag and switch alone, `all-off` turns off everything
that can go, and `random` turns off a random set. Each mode also turns off what needs a
switch that is off, and keeps `MUI_USE_SCRIPTS` unless you pass `--no-engine`.
Every run prints the flash and RAM, and fails if a build or a link fails. With
`--save`, `singles` writes `tools/feature_sizes.txt`. Then run `tools/gen_features.py`
to update the tables.

If the ARM compiler is on your `PATH` when CMake configures, `ctest` runs the same
builds as `switches_singles`, `switches_all_off`, and `switches_random`, each
with and without the engine. The host tests `rt_feature_full`, `rt_feature_bare`,
`rt_sc_feature_full`, and `rt_sc_feature_part` check that a missing feature is
refused with the right name.
