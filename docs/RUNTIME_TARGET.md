# Choose what the firmware includes

You, the firmware developer, decide what the runtime includes, not the screens.
You list the tags that you register and define the switches that the firmware has. A screen, an image, or a script that
needs something that you left out is an error, at build time if a tool checks it,
and at load time if not. Nothing is ignored silently.

This page lists every tag and switch that matters, what each needs, what each
costs, and what happens when a document needs one that is missing. It is the
reference for choosing them, and for a tool that reports what a project needs,
such as mUI Studio.

## What happens when something is missing

| A document needs | The firmware leaves out | The result |
| --- | --- | --- |
| A tag, such as `<chart>` | The tag, or its `MUI_USE_*` switch | `mui_rt_load_screen()` returns `NULL`, with `MUI_RT_E_TAG` and the tag in `error.tag`. |
| An attribute that a switch controls, such as `shadow` or `w="50%"` | `MUI_CFG_SHADOW`, `MUI_RT_PERCENT`, and the others in the next table | `mui_rt_load_screen()` returns `NULL`, with `MUI_RT_E_FEATURE` and the name of the switch in `error.tag`. |
| A script feature, such as `after()` or `animate()` | `MUI_RT_TIMERS`, `MUI_CFG_ANIM`, and the others in the next table | `mui_rt_sc_start()` returns `MUI_SC_E_FEATURE` and logs the switch. |
| `float` | `MUI_SC_FLOAT` | `mui_rt_sc_start()` returns `MUI_SC_E_FLOAT`. |

A screen records what it uses in bytes 5 to 7 of its header, when
`mui_bundle_compile_screen()` compiles it. The loader checks the bytes before it
builds anything, so a refused screen leaves no half-built tree. The loader also
refuses a screen in an older format, so compile your screens again when you
update the runtime. A script image
records what it needs in bytes 5 and 38 of its header (a 16-bit number, low byte first), and `mui_rt_sc_start()` checks it
before the scripts run.

A tool can fail the build before the firmware does. Pass what the firmware leaves
out to the compiler, and a script that uses it is an error at the first use:

| Field of `mui_sc_input_t` | Effect |
| --- | --- |
| `no_float` | `float` is an error. |
| `without` | The `MUI_RT_SCRIPT_*` bits of `mui_rt_target.h` that are an error: `FLOAT`, `TIMERS`, `ANIM`, `ASSETS`, `WATCH`, `EASING`, `ARRAYS`, `STRINGS`, `TEMPLATES`, `ATTACH`, `LISTS`. Each switch row gives its bit in `script`. |

The error is `MUI_RT_SCRIPT_ERROR` with the switch's name, for example:
``this firmware leaves this out: it is built with `MUI_SC_STRINGS=0` ``. To make the
mask, or together the `script` field of each switch that the firmware turns off.

For screens, read the bytes 5 to 7 of the compiled screen as a little-endian
number. Each bit set is a `MUI_RT_NEED_*` flag of `mui_rt_target.h`.
`mui_rt_need_name(bit)` gives the switch for bit number `bit`. The switch that
the screen needs is missing if the firmware leaves that macro out. In the
tables, the `need` field of a switch row gives its bits, and the `need` field of
the `row`, `column`, and `grid` tags gives the attributes of their children.
Each bit is in exactly one row.

## Check screens and scripts against a firmware

Give the screen compiler a *profile* of the firmware, and it refuses what that
firmware would refuse, at the first element that needs it, with its line. One
rule then holds in every tool: Studio, a build script, and `mui_screen`.

```c
static const mui_bundle_limit_t limits[] = { { "MUI_CFG_TABS_MAX", 4 } };
const mui_bundle_profile_t profile = { preset->off, limits, 1 };   /* or your own list of switches */
char error[96];
if (!mui_bundle_set_profile(&profile, error)) { /* a name that isn't in the tables */ }
/* then mui_bundle_compile_screen() as before, and for scripts: */
in.without = mui_bundle_profile_without();
```

`off` is a list of switches separated by spaces, such as the `off` of a preset.
The compiler adds each switch that needs one that is off. A limit that you leave
out has its default. `mui_bundle_set_profile(NULL, error)` turns the checks off.

| Rule | The compiler refuses | Error, after `line N: ` |
| --- | --- | --- |
| A tag that is off | The element, also a `<tab>` without `MUI_USE_TABVIEW` | ``<chart>: the firmware is built with `MUI_USE_CHART=0` `` |
| An attribute that a switch controls | The first element that uses it, naming the switch that the screen needs first | ``<panel>: the firmware is built with `MUI_CFG_SHADOW=0` `` |
| The attribute of a child of `row`, `column`, or `grid` | `grow`, `margin`, `self`, `row`, `col`, `cell`, and the spans | ``<panel>: the firmware is built with `MUI_USE_FLEX=0` `` |
| A script | `<script>` without `MUI_RT_SCRIPTS` | ``<script>: the firmware is built with `MUI_RT_SCRIPTS=0` `` |
| `MUI_CFG_TABS_MAX` | A tab past it | `<tabview> has 7 tabs: the firmware allows 6 (MUI_CFG_TABS_MAX)` |
| `MUI_CFG_CHART_SERIES_MAX` | A chart with more series | `<chart> has 4 series: the firmware allows 3 (...)` |
| `MUI_CFG_GRID_MAX` | A grid with more rows or columns | `<grid> has 9 tracks: the firmware allows 8 (...)` |
| `MUI_RT_DEPTH_MAX` | An element nested deeper | `<panel> has 17 levels: the firmware allows 16 (...)` |
| `MUI_RT_WINDOW` | An element whose strings need more bytes; set it when the screens are in external storage | `<label> has 300 bytes of strings: ...` |
| `MUI_SC_ID` | An `id` that a script can't find | `<label> has 40 bytes of id: ...` |

The other limits of the table depend on what runs, not on the screen, so the
compiler takes them and checks nothing. Scripts follow the same rule through
`mui_bundle_profile_without()`, which gives the script compiler the bits of
[the switches that are off](#what-happens-when-something-is-missing).

The `mui_screen` tool takes the same profile:

```powershell
mui_screen --preset Standard --off "MUI_USE_GRID" --limit MUI_CFG_TABS_MAX=4 home.screen home.bin
```

It prints, for example, ``home.screen: line 13: <button>: the firmware is built with `MUI_RT_PAGES=0` ``,
and exits with 1. A name that isn't in the tables exits with 2.

## Read the tables

`mui_rt_target.h` declares five tables of plain data. They have no dependencies, so
a C or C++ program can compile `rt/src/mui_rt_target_tables.c` into its own build.

```c
unsigned count;
const mui_rt_target_tag_t *tags = mui_rt_target_tags(&count);
const mui_rt_target_switch_t *switches = mui_rt_target_switches(&count);
const mui_rt_target_limit_t *limits = mui_rt_target_limits(&count);
const mui_rt_target_preset_t *presets = mui_rt_target_presets(&count);
const mui_rt_target_mem_profile_t *profiles = mui_rt_target_mem_profiles(&count);
```

| Function | What it does | Called from |
| --- | --- | --- |
| `mui_rt_target_tags()` | Returns the tags, with the C name to register, the switch that builds the widget, the switch that it needs, and the screen need bits of its children. | Any context. |
| `mui_rt_target_switches()` | Returns the switches, with the switch that each needs, what it enables, what it saves, and its screen need bits and script bits. | Any context. |
| `mui_rt_target_limits()` | Returns the limits: the macro that sets each, or none for a value that the firmware gives at run time; its default; what happens past it; where a tool can check it (`MUI_RT_CHECK_*`: at run time only, in a screen, in a script, or across the project); and the RAM that one more unit takes (`cost` and `each`). See [Shrink the limits](#shrink-the-limits). | Any context. |
| `mui_rt_target_presets()` | Returns the presets Minimal, Standard, and Full: the switches that each turns off, whether it has the engine, and the measured flash and RAM. See [Presets](#presets). | Any context. |
| `mui_rt_target_mem_profiles()` | Returns the memory profiles, the default first, and which features each allocates. See [Choose a profile](RUNTIME.md#choose-a-profile). | Any context. |
| `mui_rt_have_mask()` | Returns the `MUI_RT_NEED_*` flags that this build of the runtime has. | Any context. |
| `mui_rt_need_name()` | Returns the name of the switch for one `MUI_RT_NEED_*` bit. | Any context. |

The tables stay out of a firmware that doesn't call them: they are in their own
file for that reason. A test fails if a default in the limits table differs from
its header, if a header has a limit that the table lacks, or if a limit of the
compiler or the firmware has a cost.

### Shrink the limits

Each limit is a fixed array, sized by its macro, so it costs the same RAM whether
a screen uses it or not. On a small board, lower the limits that your project
doesn't reach. Studio reads where each unit takes RAM from `cost`, and how many
bytes from `each`, measured on a Cortex-M0+:

| `cost` | Where one more unit takes RAM |
| --- | --- |
| `MUI_RT_COST_STATIC` | Static RAM, always. |
| `MUI_RT_COST_STACK` | The stack, while a load, a layout, or a script call runs. |
| `MUI_RT_COST_MEMORY` | The screen's memory, `MUI_RT_MEM_SCREEN`, in each element that uses it. |
| `MUI_RT_COST_NONE` | Nowhere on the board: a limit of the compiler, or a size that the firmware gives. |

| Limit | Default | Bytes each | Where |
| --- | --- | --- | --- |
| `MUI_CFG_FONT_CACHE_FONTS` | 2 | 68 | Static |
| `MUI_CFG_ANIM_MAX` | 8 | 44 | Static |
| `MUI_RT_TIMER_MAX` | 8 | 36 | Static |
| `MUI_RT_NAV_DEPTH` | 4 | 24 | Static |
| `MUI_CFG_SCAN_RLE` | 2 | 80 | Static, with scanout or `MUI_CFG_RLE_STOPS` |
| `MUI_CFG_DIRTY_MAX` | 4 | 16 | Static |
| `MUI_CFG_FONT_RANGES_MAX` | 4 | 16 | Static |
| `MUI_RT_TIMER_NAME` | 24 | 8 | Static |
| `MUI_RT_PAGE_NAME` | 24 | 6 | Static |
| `MUI_SC_STACK` | 48 | 4 | Static |
| `MUI_SC_ID` | 32 | 3 | Static, fixed: it is part of the script image |
| `MUI_RT_MEM_SCREEN_SIZE`, `_DISPLAY_SIZE`, `_IMAGE_SIZE`, `_SCRIPT_SIZE`, `_STORAGE_SIZE` | 4096, 4096, 640, 1024, 512 | 1 | Static, when the feature is `MUI_RT_MEM_STATIC`; storage always |
| `MUI_SC_DEPTH` | 16 | 16 | Stack |
| `MUI_RT_DEPTH_MAX` | 16 | 12 | Stack |
| `MUI_CFG_GRID_MAX` | 8 | 4 | Stack |
| `MUI_RT_WINDOW` | 288 | 1 | Stack, with storage that isn't mapped |
| `MUI_SC_TEXT` | 64 | 1 | Stack, fixed: it is part of the script image |
| `MUI_CFG_TABS_MAX` | 6 | 8 | Memory, in each `tabview` |
| `MUI_RT_ITEMS_MAX` | 32 | 4 | Memory, in each widget that a script gives rows |
| `MUI_CFG_CHART_SERIES_MAX` | 3 | 2 | Memory, in each `chart`, with RGB565 |

`python rt/tools/size_matrix.py --gcc-prefix PATH/arm-none-eabi- limits` builds
the firmware with each static limit 8 higher, and fails if a cost differs from
the table. The stack and memory costs come from the sizes of the arrays.

## Generate the files

A generated registration list has one entry for each chosen tag, under the switch
that builds its widget. `tests/arm_all/main.c` is the model:

```c
static const mui_rt_tag_t *const tags[] = {
    &mui_rt_tag_mui,
#if MUI_USE_LABEL
    &mui_rt_tag_label,
#endif
    /* ... */
};
```

A generated config header sets each unchosen switch to 0 and leaves the rest at
their defaults. Define the switches before you include `mui/mui.h`, as in a
`-D` option, or in `mui_config.h`.

Turn off a switch together with every switch that needs it. The runtime stops the
build with a message if you leave one on without what it needs, such as
`MUI_RT_WATCH` on with `MUI_RT_HANDLERS` off.

## Tags

The cost is the flash that the firmware saves when only this tag is left out,
with the switches that need it: `<image>` includes `MUI_CFG_IMG_NINE`,
`MUI_CFG_IMG_SCALE`, and `MUI_CFG_IMG_RLE`. It isn't a sum: tags share code. `<column>` and `<tab>` share their
code with another tag. The numbers are for a Cortex-M0+, `-Os`, GCC 13.3, with the
text and number members that the tag brings.

| Element | Registration name | Switch | Needs | Flash saved |
| --- | --- | --- | --- | --- |
| `<mui>` | `mui_rt_tag_mui` | none |  | shared |
| `<label>` | `mui_rt_tag_label` | `MUI_USE_LABEL` |  | 2,216 |
| `<button>` | `mui_rt_tag_button` | `MUI_USE_BUTTON` |  | 1,520 |
| `<image>` | `mui_rt_tag_image` | `MUI_USE_IMAGE` |  | 3,356 |
| `<panel>` | `mui_rt_tag_panel` | `MUI_USE_PANEL` |  | 1,384 |
| `<separator>` | `mui_rt_tag_separator` | `MUI_USE_SEPARATOR` |  | 192 |
| `<progress>` | `mui_rt_tag_progress` | `MUI_USE_PROGRESS` |  | 436 |
| `<slider>` | `mui_rt_tag_slider` | `MUI_USE_SLIDER` |  | 760 |
| `<toggle>` | `mui_rt_tag_toggle` | `MUI_USE_TOGGLE` |  | 460 |
| `<checkbox>` | `mui_rt_tag_checkbox` | `MUI_USE_CHECKBOX` |  | 916 |
| `<radio>` | `mui_rt_tag_radio` | `MUI_USE_RADIO` |  | 728 |
| `<textfield>` | `mui_rt_tag_textfield` | `MUI_USE_TEXTFIELD` |  | 876 |
| `<listbox>` | `mui_rt_tag_listbox` | `MUI_USE_LISTBOX` |  | 2,344 |
| `<combobox>` | `mui_rt_tag_combobox` | `MUI_USE_COMBOBOX` | `MUI_USE_LISTBOX` | 876 |
| `<scrollbar>` | `mui_rt_tag_scrollbar` | `MUI_USE_SCROLLBAR` |  | 1,648 |
| `<tooltip>` | `mui_rt_tag_tooltip` | `MUI_USE_TOOLTIP` |  | 508 |
| `<grid>` | `mui_rt_tag_grid` | `MUI_USE_GRID` |  | 1,084 |
| `<textarea>` | `mui_rt_tag_textarea` | `MUI_USE_TEXTAREA` |  | 2,872 |
| `<arc>` | `mui_rt_tag_arc` | `MUI_USE_ARC` |  | 1,240 |
| `<spinner>` | `mui_rt_tag_spinner` | `MUI_USE_SPINNER` |  | 352 |
| `<roller>` | `mui_rt_tag_roller` | `MUI_USE_ROLLER` |  | 1,372 |
| `<chart>` | `mui_rt_tag_chart` | `MUI_USE_CHART` |  | 1,680 |
| `<dialog>` | `mui_rt_tag_dialog` | `MUI_USE_DIALOG` |  | 880 |
| `<tabview>` | `mui_rt_tag_tabview` | `MUI_USE_TABVIEW` |  | 1,104 |
| `<tab>` | `mui_rt_tag_tab` | `MUI_USE_TABVIEW` |  | shared |
| `<keyboard>` | `mui_rt_tag_keyboard` | `MUI_USE_KEYBOARD` |  | 1,616 |
| `<scrollview>` | `mui_rt_tag_scrollview` | `MUI_USE_SCROLLVIEW` |  | 952 |
| `<row>` | `mui_rt_tag_row` | `MUI_USE_FLEX` |  | 1,424 |
| `<column>` | `mui_rt_tag_column` | `MUI_USE_FLEX` |  | shared |

## Switches

The cost is again for one switch alone. A switch marked with an asterisk is
needed by the muis engine, so the number comes from a firmware without the
engine. A firmware that has the engine has to keep these on: `MUI_RT_SCRIPTS`,
`MUI_RT_HANDLERS`, `MUI_RT_IDS`, and `MUI_RT_PAGES`.

### Display switches

| Switch | Needs | What it enables | Flash saved | RAM saved |
| --- | --- | --- | --- | --- |
| `MUI_CFG_ANIM` |  | `animate()` in scripts, `<animate>` | 920 | 352 |
| `MUI_CFG_STATE_ANIM` | `MUI_CFG_ANIM` | Fades between the states of a widget | 124 |  |
| `MUI_CFG_EASING_EXTRA` | `MUI_CFG_ANIM` | The easings `"overshoot"` and `"bounce"` | 24 |  |
| `MUI_CFG_OBJ_STYLE` |  | Per-object style, which `bg`, `color`, `radius`, and themes set | 1,844 | 4 |
| `MUI_CFG_BORDER` | `MUI_CFG_OBJ_STYLE` | `border`, `border-color` | 332 |  |
| `MUI_CFG_SHADOW` | `MUI_CFG_OBJ_STYLE` | `shadow` | 1,296 |  |
| `MUI_CFG_OPACITY` |  | `opacity` | 600 | 4 |
| `MUI_CFG_PANEL_NONE` | `MUI_USE_PANEL` | `bg="none"` on a panel | 84 |  |
| `MUI_CFG_TOUCH_THROUGH` |  | `touch="pass"` | 72 |  |
| `MUI_CFG_IMG_NINE` | `MUI_USE_IMAGE` | Nine-patch images | 1,176 |  |
| `MUI_CFG_IMG_SCALE` | `MUI_USE_IMAGE` | Scaled images | 1,180 |  |
| `MUI_CFG_IMG_RLE` | `MUI_USE_IMAGE` | Run-length compressed images | 936 | 164 |
| `MUI_CFG_FONT_CACHE` |  | A glyph cache that speeds up text | 476 | 156 |
| `MUI_CFG_KINETIC` |  | Flick scrolling | 1,300 |  |
| `MUI_CFG_FLEX_WRAP` | `MUI_USE_FLEX` | Wrapping rows and columns | 136 |  |

### Runtime switches

| Switch | Needs | What it enables | Flash saved | RAM saved |
| --- | --- | --- | --- | --- |
| `MUI_RT_IDS` |  | `id`, `mui_rt_find()`, and everything in scripts that names an element | 172\* |  |
| `MUI_RT_HANDLERS` |  | `onclick`, `onchange`, `onsubmit`, `onchoice` | 348\* | 12 |
| `MUI_RT_WATCH` | `MUI_RT_HANDLERS` | `bind` and `mui_rt_watch()` | 172 | 4 |
| `MUI_RT_STYLE_ATTRS` | `MUI_CFG_OBJ_STYLE` | `bg`, `color`, `radius`, `border`, `shadow` in markup | 232 |  |
| `MUI_RT_PERCENT` |  | `w="50%"` | 40 |  |
| `MUI_RT_SCRIPTS` |  | `<script>` and the engine hook | 308\* | 300 |
| `MUI_RT_TIMERS` | `MUI_RT_SCRIPTS` | `after()`, `every()`, `cancel()` | 348 | 292 |
| `MUI_RT_THEME` |  | `theme` on `<mui>` | 472 |  |
| `MUI_RT_PAGES` |  | `goto`, `back`, `mui_rt_navigate()`, and a bundle of screens | 3,564\* | 188 |

### Script switches

| Switch | Needs | What it enables | Flash saved | RAM saved |
| --- | --- | --- | --- | --- |
| `MUI_SC_FLOAT` |  | The `float` type | 5,140 |  |
| `MUI_SC_ASSETS` |  | `asset()` and the functions that read one | 588 | 12 |
| `MUI_SC_ARRAYS` |  | Indexing arrays and copying structs | 176 |  |
| `MUI_SC_STRINGS` |  | `print`, `format`, `parse_int()`, and the string functions | 1,680 |  |
| `MUI_SC_TEMPLATES` |  | `template()`, copies of a template, and their parts | 952 | 12 |
| `MUI_SC_ATTACH` | `MUI_RT_HANDLERS` | `e->on()` and `e->off()` | 336 |  |
| `MUI_SC_LISTS` |  | `e->items()` and the points of a chart | 212 |  |

Everything else in `mui_config.h` and `mui_rt.h` is a limit, a format, or a
behavior that costs under 500 bytes, such as the long press and the swipe. Those
stay at their defaults in the tables.

## Dependencies

| Switch | Needs | If you turn the second off |
| --- | --- | --- |
| `MUI_USE_COMBOBOX` | `MUI_USE_LISTBOX` | The build stops with an error. |
| `MUI_RT_WATCH` | `MUI_RT_HANDLERS` | The build stops with an error. |
| `MUI_RT_STYLE_ATTRS` | `MUI_CFG_OBJ_STYLE` | The build stops with an error. |
| `MUI_RT_TIMERS` | `MUI_RT_SCRIPTS` | The build stops with an error. |
| The muis engine | `MUI_RT_SCRIPTS`, `MUI_RT_HANDLERS`, `MUI_RT_IDS`, `MUI_RT_PAGES` | The build of `mui_rt_sc.c` stops with an error. |

The tables name these in the `Needs` column. A document that uses `border`,
`shadow`, or `bg="none"` also needs `MUI_RT_STYLE_ATTRS`, so a firmware without it
refuses the screen and names `MUI_RT_STYLE_ATTRS` first.

## Presets

A preset is a named list of switches to turn off, with the size of the firmware
it makes. Each list includes every switch that needs one that is off, so a tool
can apply it as it is.

| Preset | For | Engine | Flash | RAM |
| --- | --- | --- | --- | --- |
| Minimal | Screens of labels, buttons, panels, images, rows, and simple controls, handled in C. No scripts, pages, themes, or animation. | No | 18,472 | 492 |
| Standard | Most products: scripts with whole numbers, pages, and the common widgets. It leaves out `float`, shadows, nine-patch and scaled images, flick scrolling, and the arc, chart, keyboard, roller, scrollbar, spinner, textarea, and tooltip widgets. | Yes | 50,204 | 2,280 |
| Full | Every widget and feature. | Yes | 72,464 | 2,296 |

The sizes are bytes of `tests/arm_all` for a Cortex-M0+ at `-Os`, built with
`MUI_RT_MEM_PROFILE=MUI_RT_MEM_CONSTRAINED`, without the features' blocks. RAM is
static RAM; add the blocks that your project needs: the screen's, as
[The screen's memory](RUNTIME_SIZE_BREAKDOWN.md#the-screens-memory) describes,
and the display, image, storage, and script blocks. To measure them again
after a change, run the next command and paste its rows into
`rt/src/mui_rt_target_tables.c`:

```powershell
python rt/tools/size_matrix.py --gcc-prefix PATH/arm-none-eabi- presets --table
```

The command also fails if a list lacks a switch that needs one it turns off.
`rt_feature_full` checks the same without the ARM compiler, and checks that a
preset with the engine keeps the switches that the engine needs.

## Test the switches

`rt/tools/size_matrix.py` reads the tables and builds `tests/arm_all` for a
Cortex-M0+ with `-Wall -Wextra -Werror` for the runtime. It has three modes to
test, and `presets` to measure the [presets](#presets):

```powershell
python rt/tools/size_matrix.py --gcc-prefix PATH/arm-none-eabi- singles
python rt/tools/size_matrix.py --gcc-prefix PATH/arm-none-eabi- all-off
python rt/tools/size_matrix.py --gcc-prefix PATH/arm-none-eabi- random --count 24 --seed 1
```

`singles` turns off each tag and switch alone, `all-off` turns off everything
that can go, and `random` turns off a random set. Each mode closes the set under
the dependencies, and keeps what the engine needs unless you pass `--no-engine`.
Every run prints the flash and RAM, and fails if a build or a link fails.

If the ARM compiler is on your `PATH` when CMake configures, `ctest` runs the same
builds as `switches_singles`, `switches_all_off`, and `switches_random`, each
with and without the engine. The host tests `rt_feature_full`, `rt_feature_bare`,
`rt_sc_feature_full`, and `rt_sc_feature_part` check that a missing feature is
refused with the right name, in a build with every feature and in one with the
features off.

The cost of the checks themselves, on a firmware with every tag, is under 800
bytes: about 470 for screens and 260 for scripts.
