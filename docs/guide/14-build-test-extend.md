# Build, test, and extend

This chapter is for work on mUI itself. It shows how to build each part, what the tests check, and how to add a widget of your own, in your product or in the library.

> **In this chapter:** You learn the following:
>
> - How to build the library.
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
| `MUI_COMPARE_SEEDS` | 4 | Sets how many random runs [the comparison with an older version](#compare-with-an-older-version) makes. |
| `MUI_BASELINE` | Empty | Names the commit to compare with. If it's empty, the tests use the one in `tests/compare/baseline.txt`. |

## Build Studio

Studio is in [its own repository](https://github.com/TannerHollis/mUI-Studio). Its build downloads a fixed version of mUI. To build
it with your own checkout instead, add `-DFETCHCONTENT_SOURCE_DIR_MUI=<path to mUI>` to the CMake command, which the build scripts take
from the environment variable `CMAKE_EXTRA`.

The [Studio user guide](https://github.com/TannerHollis/mUI-Studio/blob/main/docs/GUIDE.md#before-you-begin) lists what you need on each system, and how to build and start it.

## What the tests check

The following table describes the groups of tests.

| Group | What it checks |
| --- | --- |
| Behavior | Widgets, input, layout, and drivers, once for each of the six pixel formats |
| Golden checksums | That a reference scene draws exactly the same pixels as before |
| Text in bands | That text looks the same in every band height, and from every row and column |
| Comparison | That random drawing calls and random screens look the same as with an older version |
| Out of memory | A screen with every widget, with each allocation failing in turn |
| Fuzzers | Random calls, and random damage to screens and scripts. The random calls also check that each redraw looks like a redraw of the whole screen. |
| Runtime | The tags, the script VM, templates, compiled screens, and bundles |
| Script export | That a typed script does the same in the virtual machine and as exported C |
| Size | The flash and RAM of the library for a Cortex-M0, against a budget |
| Documentation | That links in these pages work, that the tag tables match the code, and that the examples run |

Studio has tests of its own, which also check that exported code draws the same screen as the library.

Build the fuzzers with a sanitizer, such as `-fsanitize=address,undefined`, to find the most errors.

The fuzz tests named `fuzz_<format>_<seed>` make the same random calls with every compiler and every build, so a seed that fails always fails again. Every 5 steps,
they also draw the whole screen again and compare it with the picture before. A difference means that a widget didn't mark an area that changed. To compare after
every step, which takes longer, configure with `-DMUI_FUZZ_LONG=ON`.

### After a deliberate drawing change

If you change how something looks, the golden test fails and prints the new checksum. First look at the result in the simulator. If it's what you want, copy the
value into `tests/golden/<format>.txt` for each format, and say why in the commit.

The comparison fails too. Commit your change, and then put the ID of that commit in `tests/compare/baseline.txt`, in a commit of its own.

### Compare with an older version

If you make the code smaller or faster, the picture must stay the same. The tests whose names start with `compare_` check that. CMake exports the
library of an older commit, the *baseline*, from the Git history into the build folder. The tests then run the same random steps with both versions, and compare the
pixels after each step. They cover the following:

- The drawing functions, with every kind of image and font, from memory and from external storage
- Screens with every widget, with input, animations, and band heights from 1 to 20 rows
- The same screens while allocations fail, where the reported errors must match too

If a picture differs, the test names the first step that differs, and prints the command that repeats the run.

The normal run takes a few seconds, and finds common mistakes. Before you finish a change to the drawing code or to a widget, make a longer run, which also finds rare ones:

```sh
cmake -B build -DMUI_COMPARE_SEEDS=100
cmake --build build
ctest --test-dir build -R compare
```

To compare with another commit or tag, add `-DMUI_BASELINE=<commit>`. Both versions must have the functions that the test programs call.

The comparison needs Git and the whole history. In a shallow clone or in a downloaded archive, CMake prints a warning, and the test list shows `compare_no_baseline` as disabled.
The comparison doesn't cover accelerator hooks, video output, or the runtime.

## Measure the size

The size tests need `clang` and `llvm-size` for the core, and `arm-none-eabi-gcc` for the runtime. If a tool is missing, CMake leaves its tests out. To see the numbers,
run the following command:

```sh
ctest --test-dir out/build/release -R size -V
```

Some tests have a budget, and fail when the build grows past it: the core with every feature (`MUI_M0_BUDGET`), the lean core (`MUI_M0_LEAN_BUDGET`), and the firmwares `size_muis_m0` (`MUI_SC_FLASH_BUDGET`, `MUI_SC_RAM_BUDGET`) and
`size_muis_lean_m0` (`MUI_SC_LEAN_FLASH_BUDGET`, `MUI_SC_LEAN_RAM_BUDGET`). The budgets of the core hold for clang 22.1, and those of the firmwares for GCC 13.3. With another version they are 0. A test whose budget is 0 prints the size, and CTest lists it as skipped. The other size tests have no budget, and only report the size.

The following table shows a whole linked firmware: the core, the runtime with labels and buttons, the script VM with one screen, and a small `main()`. The tests named in the table measure it with GCC 13.3 and `-Os` for a Cortex-M0+.

| Build | Flash | Static RAM |
| --- | ---: | ---: |
| Every feature on (`size_muis_m0`) | 42,396 bytes | 2,184 bytes |
| Every feature on, with an allocator instead of buffers (`size_muis_heap_m0`) | 42,436 bytes | 2,188 bytes |
| `ASSETS`, `STYLES`, and `TOUCH_EXTRAS` off (`size_muis_lean_m0`) | 38,888 bytes | 2,152 bytes |
| `STRINGS`, `TEMPLATES`, and `ASSETS` off (`size_muis_groups_off_m0`) | 39,344 bytes | 2,160 bytes |
| `FLOAT` off (`size_muis_nofloat_m0`) | 39,245 bytes | 2,184 bytes |
| Every feature on, link-time optimization (`size_muis_lto_m0`) | 38,553 bytes | 2,113 bytes |
| `FLOAT` off, link-time optimization (`size_muis_lto_nofloat_m0`) | 35,401 bytes | 2,113 bytes |

The RAM doesn't count the buffers that the firmware gives, such as the memory for the screen. For what each widget and feature saves, and for three complete
firmwares to compare with, see [Choose your features](11-choose-your-features.md). For where the runtime's flash goes, file by file, see the
[runtime size breakdown](../RUNTIME_SIZE_BREAKDOWN.md).

## Write a widget

A widget is a structure that starts with `mui_obj_t`, and a table of functions, the `mui_class_t`. You can write one in your firmware without a change to the library.

### Worked example: a level meter

The example [`ch12_level.c`](examples/ch12_level.c) makes a bar that changes its color above a limit. Its structure adds two fields:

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
2. Add a row to the table in `tools/gen_features.py`, and run the tool. It writes the switch, and the list in [Choose your features](11-choose-your-features.md). Measure the size first, as the tool's message says.
3. Declare the functions in `include/mui/mui.h`, with comments that say what each one copies and when it sends an event.
4. Add the wrapper class to `include/mui/mui.hpp`.
5. Add tests to `tests/test_main.c`, add the widget to `tests/test_alloc.c`, and add its name to the matrix in `tests/CMakeLists.txt`.
6. If the lean build doesn't need the widget, add its switch to the lean list in the same file.
7. Run the tests with `MUI_BUILD_MATRIX` on.

To make the widget available in screens, add a tag in `rt/src/mui_rt_widgets.c` and its row in `rt/tools/mui_rt_schema.c`. The toolbox of Studio and the groups of its
**Properties** panel are in `mUI-Studio/src/core/Schema.cpp`.

## Rules for changes

The following rules keep the library small and safe:

- Keep to C99 and integer math, and allocate only through `mui_malloc()`, which uses the memory that the firmware gave.
- Give a feature a switch only if it saves enough to be worth a choice, and make sure that the build with the switch off has no trace of it.
- Keep a failed allocation harmless: nothing half-built, and no lost value.
- Write comments and pages in the [Google developer documentation style](https://developers.google.com/style).

## What to remember

- One script builds and tests the library.
- A golden test that fails means that pixels changed. Look before you update the checksum.
- A widget is a structure, a class, a constructor, and setters that mark the area.

Next, [Limits](15-limits.md) lists what mUI can't do.
