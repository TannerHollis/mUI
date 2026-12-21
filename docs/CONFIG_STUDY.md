# Study: simpler configuration and memory

Status: a proposal. No library code has changed.

## The proposal in short

- **One file for features.** Your `mui_conf.h` holds every choice, with one prefix: `MUI_USE_`.
- **Enabling a widget is enough.** It also registers its tag and turns on what it needs.
- **No memory macros.** You describe memory once, in code. A buffer that you give is static. What you
  leave out comes from your `alloc` and `free`.
- **Two start-up calls.** `mui_begin()` starts the core. `mui_rt_begin()` starts the runtime.

| | Today | Proposed |
| --- | ---: | ---: |
| On/off switches | 80, with 4 prefixes | 49, with 1 prefix |
| Other settings | 36 | About 25 |
| Memory macros, among the settings above | 12 | 0 |
| Start-up calls with the runtime and scripts | About 10 | 2 |

The cost is 224 to 440 bytes of flash in the measured firmwares that link the same widgets.

## What is wrong today

- **Four prefixes** say the same thing: `MUI_CFG_`, `MUI_USE_`, `MUI_RT_`, and `MUI_SC_`.
- **Two rules for dependencies.** The core turns off a feature that can't work. The runtime stops the
  build with `#error`.
- **Two steps for one widget.** You enable `MUI_USE_SLIDER`, and then also register
  `mui_rt_tag_slider`. If you forget the second step, the screen fails on the device.
- **Memory is in three kinds of places.** It is spread over 12 macros, 5 start-up calls, and the
  fields of 3 structures. A firmware with the runtime does it differently from one without.
- **Many switches save almost nothing.** More than 20 of them save less than 350 bytes each.

## What other libraries do

| Library | Features | Memory | Worth taking |
| --- | --- | --- | --- |
| [LVGL 9.4](https://github.com/lvgl/lvgl/blob/v9.4.0/lv_conf_template.h) | One file, about 450 defines. What a widget needs is only a comment, such as `Requires: lv_label` | Macros choose the allocator. The default is a 64 KB pool that the library owns | One file. Not its size, its pool, or its manual dependencies |
| [Nuklear](https://github.com/Immediate-Mode-UI/Nuklear) | About 14 optional defines | The call decides: `nk_init_fixed()` takes a buffer, and `nk_init()` takes an allocator | Memory chosen in code |
| [u8g2](https://github.com/olikraus/u8g2) | The linker drops what you don't call, plus a few `U8G2_WITHOUT_` defines | The name of the setup function sets the buffer size | Let the linker do the work |
| [emWin](https://kb.segger.com/Getting_started_with_emWin) | Not checked | You pass one array to `GUI_ALLOC_AssignMemory()` | You own the array |
| [microui](https://github.com/rxi/microui) | None | Fixed arrays, sized by about 10 macros | One structure to start |

The proposal combines LVGL's single file with Nuklear's choice of memory in code. Unlike LVGL, it
resolves dependencies for you.

## Choose features

With no `mui_conf.h`, everything is on. To choose, name the file in `MUI_CONFIG_FILE`, in one of
two ways.

**Leave out what you don't want:**

```c
#define MUI_USE_CHART 0
#define MUI_USE_FLOAT 0
```

**Or list what you want:**

```c
#define MUI_USE_ALL      0
#define MUI_USE_LABEL    1
#define MUI_USE_COMBOBOX 1      /* Also turns on the list box. */
```

Three rules cover every case:

1. A feature that you turn on also turns on what it needs. If you set that to 0 yourself, the build stops and
   names both lines, because your file contradicts itself. This is the only error.
2. A feature that you don't mention is on, unless `MUI_USE_ALL` is 0.
3. A feature that you don't mention goes off when something it needs is off.

A test of these rules with five features, in the preprocessor alone, gave the right result in all six cases.

**You can also let the tool write the file.** Compiled screens already record what they need, so
`mui_screen --conf mui_conf.h *.screen` could write the shortest list for your project. This option
is new work.

### The switches that remain

- **26 widgets**, with the names they have today.
- **`MUI_USE_ALL`**, the starting point for the rest.
- **22 features:**

| Switch | Replaces | Flash saved when off |
| --- | --- | ---: |
| `MUI_USE_STYLES` | Styles for each object, borders, gradients, text spacing, style attributes, themes | 2,756 B with `SHADOW` |
| `MUI_USE_SHADOW` | Shadows | 1,296 B |
| `MUI_USE_OPACITY` | Opacity | 604 B |
| `MUI_USE_AA` | Anti-aliasing | 28 B, but it also saves drawing time |
| `MUI_USE_ANIM` | The animator, color fades, extra curves | 2,028 B, and 352 B of RAM |
| `MUI_USE_FLICK` | Flick scrolling and its bounce | 1,296 B |
| `MUI_USE_GESTURES` | Long press and swipe | About 340 B |
| `MUI_USE_MULTITOUCH` | Pinch | Not measured |
| `MUI_USE_TOUCH_EXTRAS` | Touch-through, click-up, slide-off | 560 B |
| `MUI_USE_IMG_FORMATS` | 32-bit, palette, and transparent images | About 830 B |
| `MUI_USE_IMG_RLE` | Compressed images and their stops | 936 B, and 164 B of RAM |
| `MUI_USE_IMG_SCALE` | Scaled images | 1,180 B |
| `MUI_USE_IMG_NINE` | Nine-slice images | 1,176 B |
| `MUI_USE_FONT_CACHE` | The font cache | 472 B, and 156 B of RAM |
| `MUI_USE_SCAN` | Output by whole lines | Not measured |
| `MUI_USE_PAGES` | Named pages and their history. Scripts need it | 3,564 B, from the target table |
| `MUI_USE_SCRIPTS` | The script engine | Not measured alone |
| `MUI_USE_TIMERS` | Script timers | 340 B, and 292 B of RAM |
| `MUI_USE_FLOAT` | `float` in scripts | 5,143 B |
| `MUI_USE_STRINGS` | String functions in scripts | 1,672 B |
| `MUI_USE_TEMPLATES` | Templates | 952 B |
| `MUI_USE_ASSETS` | Asset functions in scripts | 580 B |

These sizes come from one firmware for a Cortex-M0+, built with GCC 13.3 and `-Os`, with everything
else on. Savings overlap, so don't add them up.

**The small switches go away, and their features stay on:** button depth, focus outline, empty panels, kerning,
flex wrapping and automatic size, percentages, extra properties, watching, and the script groups for
arrays, lists, and `on()`. IDs and handlers also stay on with the runtime.

**Other settings** get two groups: `MUI_MAX_` for limits, such as `MUI_MAX_TABS`, and plain names for the
rest, such as `MUI_FORMAT`, `MUI_BYTE_SWAP`, and `MUI_LONG_PRESS_MS`.

## Give memory

One structure answers every memory question. There are five kinds of memory:

| Field | Holds | How to size it |
| --- | --- | --- |
| `screen` | Widgets, their texts, and the loaded screen | Run your largest screen, read `mui_mem_peak()`, and add a margin |
| `bands` | The strips of pixels being drawn | `MUI_BAND_BYTES(width, lines)`, twice for a double buffer |
| `images` | Lines of compressed images | Set by the widest image. The image tool can print it |
| `storage` | Reads from external flash | 512 bytes is a good start |
| `script` | Script variables and the stack of the scripts | Set by the bundle. The tool can print it after the change below |

- A buffer that you give is used for that purpose only.
- For a buffer that you leave out, the library calls your `alloc`.
- With neither, the library never falls back to `malloc()` on its own. `mui_begin()` reports what it can tell at the
  start, and a later need reports an error.
- Screen memory is a free list, so the next page reuses the memory of the last one. Each block adds 4 bytes and
  rounds up to 4 bytes on a 32-bit chip. Declare the array as `uint32_t` to align it.

**The script size needs new work.** Today the tools know the size of the variables, but not of the stack. The
compiler can work out the largest stack, except for recursion and variable-length arrays, which
need an allowance that you set. This changes the format of compiled scripts.

### A small board, all static

This program is complete except for your font and board functions. It has no runtime and no allocator:

```c
#include "mui/mui.h"

static uint32_t screen_ram[512];                         /* 2 KB for the widgets */
static uint32_t band_ram[MUI_BAND_BYTES(128, 8) / 4];    /* 8 lines */

int main(void)
{
    const mui_config_t config = {
        .width = 128, .height = 64, .flush = flush, .font = &font,
        .memory.screen = MUI_MEM(screen_ram),
        .memory.bands = MUI_MEM(band_ram),
    };
    if (!mui_begin(&config)) for (;;) { }

    mui_label_create(mui_screen(), "Hello");
    for (;;) {
        mui_tick(elapsed_ms());
        mui_refresh_step();
    }
}
```

### A large board, with a heap and scripts

```c
#include "mui/mui_rt.h"

int main(void)
{
    const mui_config_t config = {
        .width = 480, .height = 320, .flush = flush, .font = &font,
        .band_lines = 32, .double_buffer = true,
        .alloc = pvPortMalloc, .free = vPortFree,
    };
    const mui_rt_app_t app = { .bundle = app_bundle, .start = "home" };
    if (!mui_begin(&config) || !mui_rt_begin(&app)) for (;;) { }

    for (;;) {
        mui_tick(elapsed_ms());     /* Also runs the scripts and the page changes. */
        mui_refresh_step();
    }
}
```

To make one part static on this board, add its buffer. Nothing else changes.

## What it costs

All rows are for a Cortex-M0+ with GCC 13.3 and `-Os`. The RAM leaves out the memory blocks.

| Firmware | Today | Prototype | Difference |
| --- | ---: | ---: | ---: |
| Core only: label, button, slider | 17,318 B | 17,758 B | +440 B |
| Scripted, 3 tags, static | 42,432 B | 42,672 B | +240 B |
| Scripted, 3 tags, with an allocator | 42,488 B | 42,712 B | +224 B |
| Scripted, nothing configured | 42,432 B | 72,832 B | +30,400 B |

RAM grows by at most 20 bytes, or 64 bytes with everything on.

**The last row is the main risk.** Today the linker drops the widgets that you don't register. When enabling
registers, a runtime firmware with no `mui_conf.h` links them all. I recommend that everything stays on by
default, so that a first program works, and that the guide shows the generated file as the way to
shrink. Firmware without the runtime doesn't have this problem.

**The lean core stays within its 30,000-byte budget.** It measures 28,938 B today and 29,724 B with the
proposal and the merged switches (Cortex-M0, clang). That leaves 276 B.

> **Limit of these results:** the prototype and both examples compile and link. The new start-up code
> hasn't run, and it has no tests yet. The prototype has the new calls, but not yet the renamed switches.

## What you lose

- **Fine control** over about 30 small features.
- **The `kind` and `ctx` arguments** of the allocator. To place one kind of memory in a special region, give a buffer for it.
  FreeRTOS's functions fit as they are. An allocator that needs a pool handle, such as Zephyr's `k_heap`, needs a small wrapper.
- **Build-time checks of memory.** A buffer that is missing or too small shows when the program starts, not when it builds.
- **The three memory profiles.** Studio can keep them as presets that fill in the structure.
- **Old names.** Existing projects must change their settings and start-up code. No compatibility layer is planned.

## What changes elsewhere

- **Tags:** built-in tags register themselves. `mui_rt_register()` stays for your own tags.
- **Templates:** they behave as today, behind `MUI_USE_TEMPLATES`.
- **One source for the facts:** a single table generates the dependency rules, the tag list, the size
  tables in the guide, and the list in Studio's Target tab. It covers every
  `MUI_USE_` and `MUI_MAX_` name, and the size rules for buffers that Studio reads from macros today.
- **Fonts and images:** the runtime finds them in the bundle by name. Your own lookup function becomes optional.
  This is new code. A missing font then reports an error, where today the runtime ignores it.
- **Tools:** four source files that only a computer needs move out of the firmware's folder. The script compiler keeps working without
  `mui_conf.h`.
- **Studio:** the Studio session checked an earlier draft and found that it fits. Saved projects don't need to change.
  Export writes `mui_conf.h` and the structure. The bundle build writes both for the first time.
- **The guide:** two short chapters, "Choose your features" and "Memory", replace the scattered text.
  Measurement history and commit IDs leave the guide.

## Steps

Each step ends with all tests passing.

1. **Core:** the table and its generator, `mui_conf.h`, the merged switches, and `mui_begin()`. About 95
   files in the repository mention the names that change.
2. **Runtime:** automatic registration, `mui_rt_begin()`, one `mui_tick()`, fonts and images from the bundle, the stack size in
   compiled scripts, and the end of `MUI_RT_MEM_`.
3. **Tools:** `--conf`, and the printed sizes for scripts and images.
4. **Guide:** the two chapters, with generated tables.
5. **Studio:** the Target tab, both exports, and their tests, about 25 to 30 files. Studio stays on library v0.2.0 until this step.

The largest risks are the exporter in Studio and the new format of compiled scripts.

## Errors found in today's documentation

These statements were wrong or contradicted each other. All are corrected:

- **Chapter 12** said that the runtime firmwares have a size budget, and then that none does. None does.
- **Chapter 12** mixed sizes from different versions in one table. **Chapters 6, 8, and 10** repeated old sizes.
- **Chapter 7** said that everything but the screen is static. Chapter 4 lists five features with a choice.
- **Chapter 7** said both that the loader allocates a buffer and that it allocates nothing. Its tag list was incomplete.
- **Chapter 9** said that you must give the scripts a block. It is optional. The chapter also named the wrong storage call.
- **Chapter 10** said that no bundle firmware is measured. One is.
- **`RUNTIME_TARGET.md`** said that screens in an older format still load. The loader refuses them.
- **`RUNTIME.md`** named a function that doesn't exist, and its tag list was incomplete.
