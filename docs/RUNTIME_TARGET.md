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

A screen records what it uses in the three spare bytes of its header, when
`mui_bundle_compile_screen()` compiles it. The loader checks the bytes before it
builds anything, so a refused screen leaves no half-built tree. A screen compiled
before this field existed has the bytes at 0 and still loads. A script image
records what it needs in bytes 5 and 38 of its header (a 16-bit number, low byte first), and `mui_rt_sc_start()` checks it
before the scripts run.

A tool can fail the build before the firmware does. Pass what the firmware leaves
out to the compiler, and a script that uses it is an error at the first use:

| Field of `mui_sc_input_t` | Effect |
| --- | --- |
| `no_float` | `float` is an error. |
| `without` | The `MUI_SC_NEEDS_*` bits of `mui_sc_bc.h` that are an error: `TIMERS`, `ANIM`, `ASSETS`, `WATCH`, `EASING`, `ARRAYS`, `STRINGS`, `TEMPLATES`, `ATTACH`, `LISTS`. |

For screens, read the bytes 5 to 7 of the compiled screen as a little-endian
number. Each bit set is a `MUI_RT_NEED_*` flag of `mui_rt_target.h`.
`mui_rt_need_name(bit)` gives the switch for bit number `bit`. The switch that
the screen needs is missing if the firmware leaves that macro out.

## Read the tables

`mui_rt_target.h` declares two tables of plain data. They have no dependencies, so
a C or C++ program can compile `rt/src/mui_rt_target_tables.c` into its own build.

```c
unsigned count;
const mui_rt_target_tag_t *tags = mui_rt_target_tags(&count);
const mui_rt_target_switch_t *switches = mui_rt_target_switches(&count);
```

| Function | What it does | Called from |
| --- | --- | --- |
| `mui_rt_target_tags()` | Returns the tags, with the C name to register, the switch that builds the widget, and the switch that it needs. | Any context. |
| `mui_rt_target_switches()` | Returns the switches, with the switch that each needs, what it enables, and what it saves. | Any context. |
| `mui_rt_have_mask()` | Returns the `MUI_RT_NEED_*` flags that this build of the runtime has. | Any context. |
| `mui_rt_need_name()` | Returns the name of the switch for one `MUI_RT_NEED_*` bit. | Any context. |

Both tables stay out of a firmware that doesn't call them: they are in their own
file for that reason.

## Generate the files

A generated registration list has one entry for each chosen tag, under the switch
that builds its widget. `tests/arm_all/main.c` is the model:

```c
static const mui_rt_tag_t *const tags[] = {
    &mui_rt_tag_mui,
    &mui_rt_tag_mgui,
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

The cost is the flash that the firmware saves when only this tag is left out.
It isn't a sum: tags share code. `<column>`, `<tab>`, and `<mgui>` share their
code with another tag. The numbers are for a Cortex-M0+, `-Os`, GCC 13.3, with the
text and number members that the tag brings.

| Element | Registration name | Switch | Needs | Flash saved |
| --- | --- | --- | --- | --- |
| `<mui>` | `mui_rt_tag_mui` | none |  | shared |
| `<mgui>` | `mui_rt_tag_mgui` | none |  | shared |
| `<label>` | `mui_rt_tag_label` | `MUI_USE_LABEL` |  | 2,400 |
| `<button>` | `mui_rt_tag_button` | `MUI_USE_BUTTON` |  | 1,628 |
| `<image>` | `mui_rt_tag_image` | `MUI_USE_IMAGE` |  | 1,580 |
| `<panel>` | `mui_rt_tag_panel` | `MUI_USE_PANEL` |  | 1,428 |
| `<separator>` | `mui_rt_tag_separator` | `MUI_USE_SEPARATOR` |  | 196 |
| `<progress>` | `mui_rt_tag_progress` | `MUI_USE_PROGRESS` |  | 452 |
| `<slider>` | `mui_rt_tag_slider` | `MUI_USE_SLIDER` |  | 796 |
| `<toggle>` | `mui_rt_tag_toggle` | `MUI_USE_TOGGLE` |  | 472 |
| `<checkbox>` | `mui_rt_tag_checkbox` | `MUI_USE_CHECKBOX` |  | 944 |
| `<radio>` | `mui_rt_tag_radio` | `MUI_USE_RADIO` |  | 764 |
| `<textfield>` | `mui_rt_tag_textfield` | `MUI_USE_TEXTFIELD` |  | 912 |
| `<listbox>` | `mui_rt_tag_listbox` | `MUI_USE_LISTBOX` |  | 2,372 |
| `<combobox>` | `mui_rt_tag_combobox` | `MUI_USE_COMBOBOX` | `MUI_USE_LISTBOX` | 892 |
| `<scrollbar>` | `mui_rt_tag_scrollbar` | `MUI_USE_SCROLLBAR` |  | 1,760 |
| `<tooltip>` | `mui_rt_tag_tooltip` | `MUI_USE_TOOLTIP` |  | 560 |
| `<grid>` | `mui_rt_tag_grid` | `MUI_USE_GRID` |  | 1,432 |
| `<textarea>` | `mui_rt_tag_textarea` | `MUI_USE_TEXTAREA` |  | 2,904 |
| `<arc>` | `mui_rt_tag_arc` | `MUI_USE_ARC` |  | 1,312 |
| `<spinner>` | `mui_rt_tag_spinner` | `MUI_USE_SPINNER` |  | 392 |
| `<roller>` | `mui_rt_tag_roller` | `MUI_USE_ROLLER` |  | 1,384 |
| `<chart>` | `mui_rt_tag_chart` | `MUI_USE_CHART` |  | 2,036 |
| `<dialog>` | `mui_rt_tag_dialog` | `MUI_USE_DIALOG` |  | 956 |
| `<tabview>` | `mui_rt_tag_tabview` | `MUI_USE_TABVIEW` |  | 1,120 |
| `<tab>` | `mui_rt_tag_tab` | `MUI_USE_TABVIEW` |  | shared |
| `<keyboard>` | `mui_rt_tag_keyboard` | `MUI_USE_KEYBOARD` |  | 1,616 |
| `<scrollview>` | `mui_rt_tag_scrollview` | `MUI_USE_SCROLLVIEW` |  | 980 |
| `<row>` | `mui_rt_tag_row` | `MUI_USE_FLEX` |  | 1,768 |
| `<column>` | `mui_rt_tag_column` | `MUI_USE_FLEX` |  | shared |

## Switches

The cost is again for one switch alone. A switch marked with an asterisk is
needed by the muis engine, so the number comes from a firmware without the
engine. A firmware that has the engine has to keep these on: `MUI_RT_SCRIPTS`,
`MUI_RT_HANDLERS`, `MUI_RT_IDS`, and `MUI_RT_PAGES`.

### Display switches

| Switch | Needs | What it enables | Flash saved | RAM saved |
| --- | --- | --- | --- | --- |
| `MUI_CFG_ANIM` |  | `animate()` in scripts, `<animate>` | 932 | 352 |
| `MUI_CFG_STATE_ANIM` | `MUI_CFG_ANIM` | Fades between the states of a widget | 124 |  |
| `MUI_CFG_EASING_EXTRA` | `MUI_CFG_ANIM` | The easings `"overshoot"` and `"bounce"` | 40 |  |
| `MUI_CFG_OBJ_STYLE` |  | Per-object style, which `bg`, `color`, `radius`, `class`, and themes set | 1,140 | 4 |
| `MUI_CFG_BORDER` | `MUI_CFG_OBJ_STYLE` | `border`, `border-color` | 364 |  |
| `MUI_CFG_SHADOW` | `MUI_CFG_OBJ_STYLE` | `shadow` | 1,316 |  |
| `MUI_CFG_OPACITY` |  | `opacity` | 636 | 4 |
| `MUI_CFG_PANEL_NONE` | `MUI_USE_PANEL` | `bg="none"` on a panel | 108 |  |
| `MUI_CFG_TOUCH_THROUGH` |  | `touch="pass"` | 132 |  |
| `MUI_CFG_IMG_NINE` | `MUI_USE_IMAGE` | Nine-patch images | 1,176 |  |
| `MUI_CFG_IMG_SCALE` | `MUI_USE_IMAGE` | Scaled images | 1,180 |  |
| `MUI_CFG_IMG_RLE` | `MUI_USE_IMAGE` | Run-length compressed images | 936 | 164 |
| `MUI_CFG_FONT_CACHE` |  | A glyph cache that speeds up text | 476 | 156 |
| `MUI_CFG_KINETIC` |  | Flick scrolling | 1,300 |  |
| `MUI_CFG_FLEX_WRAP` | `MUI_USE_FLEX` | Wrapping rows and columns | 144 |  |

### Runtime switches

| Switch | Needs | What it enables | Flash saved | RAM saved |
| --- | --- | --- | --- | --- |
| `MUI_RT_IDS` |  | `id`, `mui_rt_find()`, and everything in scripts that names an element | 264\* |  |
| `MUI_RT_HANDLERS` |  | `onclick`, `onchange`, `onsubmit`, `onchoice` | 536\* | 12 |
| `MUI_RT_WATCH` | `MUI_RT_HANDLERS` | `bind` and `mui_rt_watch()` | 184 | 4 |
| `MUI_RT_STYLE_ATTRS` | `MUI_CFG_OBJ_STYLE` | `bg`, `color`, `radius`, `border`, `shadow` in markup | 872 |  |
| `MUI_RT_CLASSES` | `MUI_RT_STYLE_ATTRS` | `<style>` and `class` | 900 |  |
| `MUI_RT_PERCENT` |  | `w="50%"` | 108 |  |
| `MUI_RT_SCRIPTS` |  | `<script>` and the engine hook | 588\* | 304 |
| `MUI_RT_TIMERS` | `MUI_RT_SCRIPTS` | `after()`, `every()`, `cancel()` | 364 | 292 |
| `MUI_RT_THEME` |  | `theme` on `<mui>` | 568 |  |
| `MUI_RT_PAGES` |  | `goto`, `back`, `mui_rt_navigate()`, and a bundle of screens | 6,724\* | 192 |

### Script switches

| Switch | Needs | What it enables | Flash saved | RAM saved |
| --- | --- | --- | --- | --- |
| `MUI_SC_FLOAT` |  | The `float` type | 5,160 |  |
| `MUI_SC_ASSETS` |  | `asset()` and the functions that read one | 620 | 12 |
| `MUI_SC_ARRAYS` |  | Indexing arrays and copying structs | 196 |  |
| `MUI_SC_STRINGS` |  | `print`, `format`, `parse_int()`, and the string functions | 1,680 |  |
| `MUI_SC_TEMPLATES` |  | `template()`, copies of a template, and their parts | 1,020 | 12 |
| `MUI_SC_ATTACH` | `MUI_RT_HANDLERS` | `e->on()` and `e->off()` | 324 |  |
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
| `MUI_RT_CLASSES` | `MUI_RT_STYLE_ATTRS` | The build stops with an error. |
| `MUI_RT_TIMERS` | `MUI_RT_SCRIPTS` | The build stops with an error. |
| The muis engine | `MUI_RT_SCRIPTS`, `MUI_RT_HANDLERS`, `MUI_RT_IDS`, `MUI_RT_PAGES` | The build of `mui_rt_sc.c` stops with an error. |

The tables name these in the `Needs` column. A document that uses `border`,
`shadow`, or `bg="none"` also needs `MUI_RT_STYLE_ATTRS`, so a firmware without it
refuses the screen and names `MUI_RT_STYLE_ATTRS` first.

## Test the switches

`rt/tools/size_matrix.py` reads the tables and builds `tests/arm_all` for a
Cortex-M0+ with `-Wall -Wextra -Werror` for the runtime. It has three modes:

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
