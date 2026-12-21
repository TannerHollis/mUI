# Build, test, and extend

This chapter is for work on mUI itself. It shows how to build each part, what the tests check, and how to add a widget of your own, in your product or in the library.

> **In this chapter:** You learn the following:
>
> - How to build the library and Studio.
> - What the tests check, and what to do when a drawing test fails.
> - How to measure the size of the library.
> - How to write a widget.

## Build the library

You need CMake 3.16 or later, Ninja, and a C and C++ compiler. The following table shows where they come from on each system, and what has been tested.

| System | What you need | Tested |
| --- | --- | --- |
| Windows | Visual Studio with the C++ workload, which includes CMake and Ninja. Run the commands in a Developer PowerShell for Visual Studio. | Built, and all tests run, with MSVC |
| Linux | GCC or Clang, CMake, and Ninja from your distribution. The simulator also needs the development files of X11 or Wayland. | Built on Ubuntu 24.04 in WSL, with GCC 13 and Clang 20. All tests run, except the size tests. |
| macOS | The Xcode command line tools, CMake, and Ninja | Nobody has built it there yet |

To configure, build, and test, run the following commands from the folder of the repository:

```sh
cmake -S . -B out/build/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DSDL_SHARED=OFF -DSDL_STATIC=ON
cmake --build out/build/release
ctest --test-dir out/build/release
```

The commands build the library, the runtime, `mui_bake`, the simulator, and the tests. If you don't need the simulator, add `-DMUI_BUILD_SIM=OFF` to the first
command. Linux then doesn't need the files of X11 or Wayland.

On Windows, `scripts\configure_and_build.bat` runs the same commands from any prompt. It finds Visual Studio itself, and prints `BUILD_OK` when everything passes.

Without `-G Ninja`, CMake picks a generator for your system. Visual Studio's generator builds several configurations, so `ctest` then needs `-C Debug`.

The following table lists the options that you can pass to CMake with `-D`.

| Option | Default | What it does |
| --- | --- | --- |
| `MUI_FORMAT` | `RGB565` | Sets the pixel format of the library and the simulator. The tests build all six. |
| `MUI_BUILD_TOOLS` | On | Builds `mui_bake`. Turn it off for a cross build. |
| `MUI_BUILD_SIM` | On | Builds the simulator and the runtime demo. |
| `MUI_BUILD_TESTS` | On | Builds the tests. |
| `MUI_BUILD_MATRIX` | Off | Builds the library once with each widget turned off. |

## Build Studio

Studio is in [its own repository](https://github.com/TannerHollis/mUI-Studio). Its build downloads a fixed version of mUI. To build
it with your own checkout instead, add `-DFETCHCONTENT_SOURCE_DIR_MUI=<path to mUI>` to the CMake command, which the build scripts take
from the environment variable `CMAKE_EXTRA`.

You need Qt 6.5 or later with its SVG module. The following table shows what else you need, and what has been tested.

| System | What you need | Tested |
| --- | --- | --- |
| Windows | Visual Studio 2022 or later, and Qt for MSVC 64-bit | Built, all tests run, and the program used, with Qt 6.9 |
| Linux | GCC, CMake, Ninja, and Qt. To open the window, you also need `libxcb-cursor0`. | Built, and all tests run without a window, on Ubuntu 24.04 in WSL, with GCC 13 and Qt 6.9. The window opens there, but nobody has used the program in it. A native Linux desktop is untried. |
| macOS | | Nobody has built it there yet |

Ubuntu 24.04 packages Qt 6.4, which is too old. The [Studio user guide](https://github.com/TannerHollis/mUI-Studio/blob/main/docs/GUIDE.md#before-you-begin) lists the packages to install.

On Windows, run the following command in the folder of Studio:

```powershell
.\build.bat
```

The script builds into `out\studio`, runs the tests of Studio, and prints `STUDIO_OK`. If Qt isn't in `C:\Qt\6.9.0\msvc2022_64`, set `QT_DIR` first. The program is
`out\studio\mui-studio.exe`.

On Linux, run the following command:

```sh
sh build.sh
```

This script does the same, and it looks for Qt in `~/Qt/6.9.0/gcc_64` unless you set `QT_DIR`. The program is `out/studio/mui-studio`.

## What the tests check

The following table describes the groups of tests.

| Group | What it checks |
| --- | --- |
| Behavior | Widgets, input, layout, and drivers, once for each of the six pixel formats |
| Golden checksums | That a reference scene draws exactly the same pixels as before |
| Out of memory | A screen with every widget, with each allocation failing in turn |
| Fuzzers | Random calls, and random damage to screens and scripts |
| Runtime | The tags, the script VM, templates, compiled screens, and bundles |
| Script export | That a typed script does the same in the virtual machine and as exported C |
| Size | The flash and RAM of the library for a Cortex-M0, against a budget |
| Documentation | That links in these pages work, that the tag tables match the code, and that the examples run |
| Studio | The editor, the exporters, and that exported code draws the same screen |

Build the fuzzers with a sanitizer, such as `-fsanitize=address,undefined`, to find the most errors.

### After a deliberate drawing change

If you change how something looks, the golden test fails and prints the new checksum. First look at the result in the simulator. If it's what you want, copy the
value into `tests/golden/<format>.txt` for each format, and say why in the commit.

## Measure the size

The size tests need `clang` and `llvm-size` for the core, and `arm-none-eabi-gcc` for the runtime. If a tool is missing, CMake leaves its tests out. To see the numbers,
run the following command:

```sh
ctest --test-dir out/build/release -R size -V
```

The lean core has a budget, `MUI_M0_LEAN_BUDGET`, and so do the firmwares with the runtime. A test fails when its build grows past the budget. The core with every feature on only
reports its size, unless you set `MUI_M0_BUDGET`.

The following table shows a whole linked firmware: the parts of the core that it uses, the runtime with two tags, the script VM with one screen and 1 KB of script memory, and a small `main()`. The tests named in the table measure it with GCC 13 and `-Os` for a Cortex-M0+, and they only report it: none has a budget yet.

| Build | Flash | Static RAM |
| --- | ---: | ---: |
| Every feature on (`size_muis_m0`) | 42,500 bytes | 2,268 bytes |
| Lean: asset calls, optional runtime properties, watching, themes, and touch options off (`size_muis_lean_m0`) | 40,924 bytes | 2,244 bytes |
| The five language groups and the asset calls off (`size_muis_groups_off_m0`) | 37,956 bytes | 3,240 bytes |
| The same, and `MUI_SC_FLOAT=0` (`size_muis_groups_off_nofloat_m0`) | 33,316 bytes | 3,240 bytes |
| Every feature on, `MUI_SC_FLOAT=0` (`size_muis_nofloat_m0`) | 37,136 bytes | 3,268 bytes |
| Lean, `MUI_SC_FLOAT=0` (`size_muis_lean_nofloat_m0`) | 35,372 bytes | 3,244 bytes |
| Every feature on, link-time optimization (`size_muis_lto_m0`) | 36,588 bytes | 3,164 bytes |
| Link-time optimization and `MUI_SC_FLOAT=0` (`size_muis_lto_nofloat_m0`) | 31,477 bytes | 3,164 bytes |

The first two rows are from commit `60284ac`, and the others from `6295bd8`, with GCC 13.3. The RAM
doesn't count the memory blocks, such as the 4,096 bytes of screen memory. Since `2ee8ceb` the script
block counts with the blocks, so the older rows show about 1 KB more RAM than a build today. For what
each memory profile costs, see [Memory](04-core.md#memory).

The runtime also names three starting points for a firmware, which Studio's target profile offers.
At commit `60284ac` on a Cortex-M0+, built with the Constrained memory profile and without the
memory blocks, **Minimal** (panels, labels, buttons, and rows and columns) is 18,472 bytes of flash
and 492 bytes of RAM, **Standard** is 50,204 and 2,280, and **Full** is 72,464 and 2,296. `mui_rt_target_presets()` returns them.

For where the runtime's flash goes, see the
[runtime size breakdown](../RUNTIME_SIZE_BREAKDOWN.md). It has the totals, the cost of each layer,
file, and large symbol, each switch measured on its own, and the RAM, at commit `6ea2ceb`. It also
gives the one command that measures them again, `rt/tools/size_breakdown.py`.

## Choose what your firmware includes

You decide what the firmware includes, not the screens. You register the tags that you want, and
you set the `MUI_USE_*`, `MUI_CFG_*`, `MUI_RT_*`, and `MUI_SC_*` switches. Something that a screen or
a script needs and the firmware leaves out is an error, not a silent gap:

- A tag that isn't registered: `mui_rt_load_screen()` returns `NULL` with `MUI_RT_E_TAG`, and the
  tag in `error.tag`.
- An attribute whose switch is off, such as `shadow` without `MUI_CFG_SHADOW`: `MUI_RT_E_FEATURE`,
  with the name of the switch in `error.tag`.
- A script feature whose switch is off, such as `after()` without `MUI_RT_TIMERS`:
  `mui_rt_sc_start()` returns `MUI_SC_E_FEATURE` and logs the switch. `float` without
  `MUI_SC_FLOAT` gives `MUI_SC_E_FLOAT`.

The loader checks before it builds anything, so a refused screen leaves no half-built tree.

Some switches need others, and `mui_rt.h` stops the build with `#error` if you break one of these four pairs:
`MUI_USE_COMBOBOX` needs `MUI_USE_LISTBOX`, `MUI_RT_WATCH` needs `MUI_RT_HANDLERS`,
`MUI_RT_STYLE_ATTRS` needs `MUI_CFG_OBJ_STYLE`, and `MUI_RT_TIMERS` needs `MUI_RT_SCRIPTS`. The tests `switches_*` build every switch on its own and
in sets.
[Choose what the firmware includes](../RUNTIME_TARGET.md) lists every tag and switch, what each
one needs, and what each one costs in flash. [Shrink the limits](../RUNTIME_TARGET.md#shrink-the-limits)
gives the RAM that each unit of a limit takes. The page also shows how to fail the build on your PC
instead of the load on the device. After **Build Bundle** or **Export C Code**, Studio's build log
lists the tags and switches that your project uses:
[See what the firmware needs](https://github.com/TannerHollis/mUI-Studio/blob/main/docs/GUIDE.md#see-what-the-firmware-needs).

## Write a widget

A widget is a structure that starts with `mui_obj_t`, and a table of functions, the `mui_class_t`. You can write one in your firmware without a change to the library.

### Worked example: a level meter

The example [`ch13_level.c`](examples/ch13_level.c) makes a bar that changes its color above a limit. Its structure adds two fields:

```c
typedef struct {
    mui_obj_t o;
    uint8_t value, limit;                   /* 0 to 100 */
} level_t;
```

The draw function gets the object, a canvas, and the object's rectangle in screen coordinates. The library has already set the clipping:

```c
static void level_draw(mui_obj_t *o, mui_canvas_t *c, mui_rect_t r)
{
    const level_t *l = (const level_t *)o;
    const mui_style_t *s = mui_obj_style(o);
    mui_rect_t bar = r;
    bar.w = (int16_t)(r.w * l->value / 100);
    mui_draw_fill(c, r, s->control);        /* the track */
    mui_draw_fill(c, bar, l->value > l->limit ? MUI_RGB(211, 54, 130) : s->accent);
}

static const mui_class_t level_class = { .draw = level_draw };
```

The constructor allocates the object. The library sets the new fields to zero, and it frees the structure when the object is deleted:

```c
mui_obj_t *level_create(mui_obj_t *parent, uint8_t limit)
{
    mui_obj_t *o = mui_obj_new(parent, &level_class, sizeof(level_t));
    if (!o) return NULL;                    /* out of memory */
    ((level_t *)o)->limit = limit;          /* the rest is zero */
    mui_obj_set_size(o, 100, 12);
    return o;
}
```

The setter follows the rules of the library: it checks the type, ignores a value that didn't change, and marks the area. It draws nothing:

```c
void level_set(mui_obj_t *o, uint8_t value)
{
    if (!mui_obj_is(o, &level_class)) return;   /* another kind of object, or deleted, or NULL */
    level_t *l = (level_t *)o;
    if (value > 100) value = 100;
    if (value == l->value) return;          /* nothing to redraw */
    l->value = value;
    mui_obj_invalidate(o);
}
```

> **Important:** A draw function runs once for each band, so it can run many times for one frame. Don't change the object in it, and don't count on how often it runs.

### The other functions of a class

Fill in only what your widget needs. The following table lists the members.

| Member | When the library calls it |
| --- | --- |
| `draw` | For each band that touches the object. |
| `input` | When the object is offered a press, a drag, a release, a wheel step, or a key. Return `true` if you handled it. |
| `layout` | Before a refresh, when something in the tree moved or changed its size. Place your children here. |
| `tick` | From `mui_tick()`, with the elapsed milliseconds. |
| `destroy` | Before the object is freed. Free what your widget allocated. |
| `forget` | When another object is deleted. Drop your pointer to it, if you have one. |
| `focus` | This is a value, not a function. It says whether the object can have the focus, and whether an encoder can adjust it. |
| `font_offset` | This is a value too. It lets `mui_obj_set_font()` find the font in your structure. |

## Add a widget to the library

To make a widget part of mUI, do the following:

1. Put it in `src/widgets/<name>.c`, inside `#if MUI_USE_<NAME>`. The build finds the file by itself.
2. Add the switch to `include/mui/mui_config.h`, with a default of 1.
3. Declare the functions in `include/mui/mui.h`, with comments that say what each one copies and when it sends an event.
4. Add the wrapper class to `include/mui/mui.hpp`.
5. Add tests to `tests/test_main.c`, add the widget to `tests/test_alloc.c`, and add its name to the matrix in `tests/CMakeLists.txt`.
6. If the lean build doesn't need the widget, add its switch to the lean list in the same file.
7. Run the tests with `MUI_BUILD_MATRIX` on.

To make the widget available in screens, add a tag in `rt/src/mui_rt_widgets.c` and its row in `rt/src/mui_rt_schema.c`. The toolbox of Studio and the groups of its
**Properties** panel are in `mUI-Studio/src/core/Schema.cpp`.

## Rules for changes

The following rules keep the library small and safe:

- Keep to C99 and integer math, and allocate only through `mui_malloc()`.
- Put each optional feature behind a switch, and make sure that the build with the switch off has no trace of it.
- Keep a failed allocation harmless: nothing half-built, and no lost value.
- Write comments and pages in the [Google developer documentation style](https://developers.google.com/style).

## What to remember

- One script builds and tests the library, and another one does the same for Studio.
- A golden test that fails means that pixels changed. Look before you update the checksum.
- A widget is a structure, a class, a constructor, and setters that mark the area.

Next, [Limits](14-limits.md) lists what mUI can't do.
