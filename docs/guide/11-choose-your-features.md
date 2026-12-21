# Choose your features

Your build has every widget and feature until you choose. This chapter shows how to choose, and what each choice saves.

> **In this chapter:** You learn the following:
>
> - Where your choices go.
> - How to let a tool make them from your screens.
> - What each widget and feature costs in flash.
> - How to change a limit, such as the number of tabs.

## Make a configuration file

Put your choices in one header, for example `mui_conf.h`, and give its name to the compiler:

```text
-DMUI_CONFIG_FILE='"mui_conf.h"'
```

Every file of the library and of your program must be compiled with the same choices. The file has three kinds of lines:

| Name | What it sets | Example |
| --- | --- | --- |
| `MUI_USE_...` | Whether a widget or a feature is in: 1 or 0 | `#define MUI_USE_CHART 0` |
| `MUI_MAX_...` | A limit | `#define MUI_MAX_TABS 4` |
| `MUI_FORMAT` and a few more | The pixels, and times and distances such as the length of a long press | `#define MUI_FORMAT MUI_FMT_RGB565` |

Memory isn't in this file. You give it in your code, as [Memory](12-memory.md) explains.

## Choose what is in

There are two ways to choose. **To leave out a few things**, set them to 0:

```c
#define MUI_USE_CHART 0
#define MUI_USE_KEYBOARD 0
```

**To list what you want**, turn everything off first:

```c
#define MUI_USE_ALL 0
#define MUI_USE_LABEL 1
#define MUI_USE_BUTTON 1
#define MUI_USE_COMBOBOX 1      /* also turns on the list box, which it needs */
```

A feature turns on what it needs. The build stops with an error only if you set a feature to 1 and something that it needs to 0. The message
names both.

With the runtime, a widget that is in the build also has its tag. You don't register it.

## Let a tool choose

If your screens are in files, `mui_screen` can write the configuration file for you:

```sh
mui_screen --conf mui_conf.h home.screen settings.screen
```

You can also give it a bundle, a compiled screen, or a script image. A bundle gives the best result, because it includes what your scripts use, and the tool
then prints how much memory the scripts and the images need.

The tool turns on what your files use. It can't see two things:

- **Features that a file doesn't record**, such as flick scrolling. They stay on, in a list of their own at the end of the file.
- **Widgets that your C code creates.** You add these.

To add your own choices, put them in a second header that ends with the generated one, and name the second header in `MUI_CONFIG_FILE`:

```c
#define MUI_USE_CHART 1         /* our C code makes a chart */
#define MUI_USE_FLICK 0         /* no flick scrolling */
#include "mui_conf.h"           /* made by mui_screen --conf */
```

## Every widget and feature

The following tables list everything that you can choose. **Flash saved** is what the firmware loses when you turn the feature off, together with everything
that needs it. Your own saving can differ, because features share code.

<!-- begin gen_features.py -->

### Widgets

| Widget | Switch | Tags in a screen | Flash saved |
| --- | --- | --- | ---: |
| Text | `MUI_USE_LABEL` | `<label>` | 2,216 bytes |
| A button | `MUI_USE_BUTTON` | `<button>` | 1,516 bytes |
| An image | `MUI_USE_IMAGE` | `<image>` | 4,220 bytes |
| A box that holds other widgets | `MUI_USE_PANEL` | `<panel>` | 1,360 bytes |
| A line between widgets | `MUI_USE_SEPARATOR` | `<separator>` | 184 bytes |
| A progress bar | `MUI_USE_PROGRESS` | `<progress>` | 424 bytes |
| A slider | `MUI_USE_SLIDER` | `<slider>` | 732 bytes |
| An on/off switch | `MUI_USE_TOGGLE` | `<toggle>` | 456 bytes |
| A check box | `MUI_USE_CHECKBOX` | `<checkbox>` | 912 bytes |
| A radio button | `MUI_USE_RADIO` | `<radio>` | 724 bytes |
| One line of text that the user edits | `MUI_USE_TEXTFIELD` | `<textfield>` | 864 bytes |
| Several lines of text that the user edits | `MUI_USE_TEXTAREA` | `<textarea>` | 2,736 bytes |
| An on-screen keyboard | `MUI_USE_KEYBOARD` | `<keyboard>` | 1,216 bytes |
| A list that scrolls | `MUI_USE_LISTBOX` | `<listbox>` | 2,216 bytes |
| A list that drops down. Needs `LISTBOX`. | `MUI_USE_COMBOBOX` | `<combobox>` | 872 bytes |
| A wheel of choices | `MUI_USE_ROLLER` | `<roller>` | 1,220 bytes |
| A view that scrolls its content | `MUI_USE_SCROLLVIEW` | `<scrollview>` | 940 bytes |
| A scroll bar | `MUI_USE_SCROLLBAR` | `<scrollbar>` | 1,624 bytes |
| Rows and columns of widgets | `MUI_USE_GRID` | `<grid>` | 1,060 bytes |
| A row or a column that places its widgets | `MUI_USE_FLEX` | `<row>`, `<column>` | 1,396 bytes |
| Pages with tabs. Needs `PANEL`. | `MUI_USE_TABVIEW` | `<tabview>`, `<tab>` | 1,092 bytes |
| A message with buttons. Needs `LABEL` and `BUTTON`. | `MUI_USE_DIALOG` | `<dialog>` | 876 bytes |
| A hint next to a widget | `MUI_USE_TOOLTIP` | `<tooltip>` | 492 bytes |
| A round gauge or dial | `MUI_USE_ARC` | `<arc>` | 1,224 bytes |
| A turning busy mark | `MUI_USE_SPINNER` | `<spinner>` | 344 bytes |
| A chart of lines or bars | `MUI_USE_CHART` | `<chart>` | 1,588 bytes |

### Looks, touch, images, and fonts

| Feature | Switch | Flash saved |
| --- | --- | ---: |
| A style for each object, borders, gradients, text spacing, `class`, and themes | `MUI_USE_STYLES` | 2,728 bytes |
| Soft shadows: `shadow`. Needs `STYLES`. | `MUI_USE_SHADOW` | 1,260 bytes |
| Widgets that let what is behind them show: `opacity` | `MUI_USE_OPACITY` | 680 bytes |
| Smooth edges on rounded shapes and arcs | `MUI_USE_AA` | 24 bytes |
| Animations, `animate()` in scripts, and fades between a widget's states | `MUI_USE_ANIM` | 1,636 bytes |
| Lists and views that keep moving after a flick, and bounce at their ends | `MUI_USE_FLICK` | 1,296 bytes |
| Long press and swipe | `MUI_USE_GESTURES` | 300 bytes |
| A second finger, and pinch | `MUI_USE_MULTITOUCH` | 484 bytes |
| Touches that pass labels, clicks that reach the parents, and `touch="pass"` | `MUI_USE_TOUCH_EXTRAS` | 612 bytes |
| 32-bit, palette, and transparent images. Needs `IMAGE`. | `MUI_USE_IMG_FORMATS` | 848 bytes |
| Run-length compressed images. Needs `IMAGE`. | `MUI_USE_IMG_RLE` | 908 bytes |
| Scaled images. Needs `IMAGE`. | `MUI_USE_IMG_SCALE` | 1,188 bytes |
| Nine-slice and tiled images. Needs `IMAGE`. | `MUI_USE_IMG_NINE` | 1,176 bytes |
| A cache for fonts in external storage | `MUI_USE_FONT_CACHE` | 504 bytes |

### Runtime

| Feature | Switch | Flash saved |
| --- | --- | ---: |
| Screens from a bundle, `goto`, `back`, and `mui_rt_navigate()` | `MUI_USE_PAGES` | 20,243 bytes |
| Scripts: `<script>`. Needs `PAGES`. | `MUI_USE_SCRIPTS` | 17,879 bytes |
| `after()`, `every()`, `cancel()`. Needs `SCRIPTS`. | `MUI_USE_TIMERS` | 344 bytes |

### Script features, which need `SCRIPTS`

| Feature | Switch | Flash saved |
| --- | --- | ---: |
| The `float` type | `MUI_USE_FLOAT` | 3,151 bytes |
| `print`, `format`, `parse_int()`, and the string functions | `MUI_USE_STRINGS` | 1,356 bytes |
| `template()`, copies of a template, and their parts | `MUI_USE_TEMPLATES` | 936 bytes |
| `asset()` and the functions that read one | `MUI_USE_ASSETS` | 564 bytes |

<!-- end gen_features.py -->

`MUI_USE_SCAN`, whole lines on request for VGA, DVI, and RGB panels, is the only feature that is off until you turn it on.

The numbers are for a Cortex-M0+, built with GCC and `-Os`, from a firmware that has the runtime and every feature. If you build with `--gc-sections`, the
linker already drops a widget that nothing in your program refers to. With the runtime, every tag refers to its widget, so only the switch removes it.

## Three sizes to compare with

The following table shows three complete firmwares with the runtime, built the same way:

| Firmware | What is in it | Flash | Static RAM |
| --- | --- | ---: | ---: |
| Minimal | Panels, labels, buttons, rows, and columns. No scripts. | 23,213 bytes | 568 bytes |
| Standard | Most widgets, and scripts | 53,229 bytes | 2,372 bytes |
| Full | Everything except video output | 72,576 bytes | 2,388 bytes |

Without the runtime, a C program that uses the whole core library takes less: see [Measure the size](14-build-test-extend.md#measure-the-size). The static RAM leaves out the
memory for your screens and the display, which [Memory](12-memory.md) covers.

## Change a limit

A limit sets the size of an array, so a lower one saves RAM and a higher one lets you do more. The lowest value is 1. The following table lists the limits of the core:

| Limit | Default | What it counts |
| --- | ---: | --- |
| `MUI_MAX_DIRTY` | 4 | Changed areas that the library tracks apart |
| `MUI_MAX_GRID` | 8 | Rows, or columns, in one grid |
| `MUI_MAX_TABS` | 6 | Tabs in one tab view |
| `MUI_MAX_CHART_SERIES` | 3 | Series in one chart |
| `MUI_MAX_ANIMS` | 8 | Animations that run at once, about 40 bytes of RAM each |
| `MUI_MAX_FONT_RANGES` | 4 | Character ranges that the library reads from one font |
| `MUI_MAX_CACHED_FONTS` | 2 | Fonts in external storage that the font cache remembers |
| `MUI_MAX_RLE_STOPS` | 2 | Compressed images that share a line before drawing gets slow, about 80 bytes of RAM each |

The runtime has limits too. [Choose what the firmware includes](../RUNTIME_TARGET.md#shrink-the-limits) lists them.

## If a screen needs something that you left out

The runtime tells you. It checks a screen before it builds anything, so a refused screen leaves nothing half-built:

- For a missing widget, the load fails with `MUI_RT_E_TAG`.
- For a missing feature, the load fails with `MUI_RT_E_FEATURE` and the name of the switch.
- For a script that needs a missing feature, `mui_rt_begin()` returns false, and the log names the switch.

To find this out on your computer instead, compile the screen for your firmware's choices, as in
[Choose what the firmware includes](../RUNTIME_TARGET.md).

## What to remember

- One header has all your choices: `MUI_USE_` for features, and `MUI_MAX_` for limits.
- Everything is on until you choose, and a feature turns on what it needs.
- `mui_screen --conf` writes the header from your screens.

Next, [Memory](12-memory.md) shows how to give the library its RAM.
