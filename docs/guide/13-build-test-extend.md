# Build, test, and extend

This chapter is for work on mUI itself. It shows how to build each part, what the tests check, and how to add a widget of your own, in your product or in the library.

> **In this chapter:** You learn the following:
>
> - How to build the library and Studio.
> - What the tests check, and what to do when a drawing test fails.
> - How to measure the size of the library.
> - How to write a widget.

## Build the library

You need Windows, and Visual Studio with the C++ workload, which includes CMake and Ninja. To configure, build, and test, run the following command from the
folder of the repository:

```powershell
scripts\configure_and_build.bat
```

The script builds the library, the runtime, `mui_bake`, the simulator, and the tests in `out\build\release`. It prints `BUILD_OK` when everything passes.

To use CMake directly, open a Developer PowerShell for Visual Studio, and run these commands:

```powershell
cmake -S . -B out/build/default
cmake --build out/build/default
ctest --test-dir out/build/default -C Debug
```

The default generator on Windows builds several configurations, so `ctest` needs `-C Debug`. With `-G Ninja`, leave `-C Debug` out.

The following table lists the options that you can pass to CMake with `-D`.

| Option | Default | What it does |
| --- | --- | --- |
| `MUI_FORMAT` | `RGB565` | Sets the pixel format of the library and the simulator. The tests build all six. |
| `MUI_BUILD_TOOLS` | On | Builds `mui_bake`. Turn it off for a cross build. |
| `MUI_BUILD_SIM` | On | Builds the simulator and the runtime demo. |
| `MUI_BUILD_TESTS` | On | Builds the tests. |
| `MUI_RT_TS` | On | Builds the TinyScript engine. |
| `MUI_BUILD_MATRIX` | Off | Builds the library once with each widget turned off. |

## Build Studio

You need Visual Studio 2022 or later, and Qt 6.5 or later for MSVC 64-bit. Run the following command:

```powershell
studio\build.bat
```

The script builds into `out\studio`, runs the tests of Studio, and prints `STUDIO_OK`. If Qt isn't in `C:\Qt\6.9.0\msvc2022_64`, set `QT_DIR` first. The program is
`out\studio\mui-studio.exe`.

## What the tests check

The following table describes the groups of tests.

| Group | What it checks |
| --- | --- |
| Behavior | Widgets, input, layout, and drivers, once for each of the six pixel formats |
| Golden checksums | That a reference scene draws exactly the same pixels as before |
| Out of memory | A screen with every widget, with each allocation failing in turn |
| Fuzzers | Random calls, and random damage to documents and scripts |
| Runtime | The parser, the tags, both script engines, packed documents, compiled screens, and bundles |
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

```powershell
ctest --test-dir out\build\release -R size -V
```

The lean core has a budget, `MUI_M0_LEAN_BUDGET`, and so do the firmwares with the runtime. A test fails when its build grows past the budget. The core with every feature on only
reports its size, unless you set `MUI_M0_BUDGET`.

The following table shows a whole linked firmware: the parts of the core that it uses, the runtime with two tags, the TinyScript engine, and a small `main()`. It was measured with GCC 13 and `-Os` for a Cortex-M0+ at commit `2af8105`.

| Build | Flash | Static RAM |
| --- | ---: | ---: |
| Every feature on | 45,970 bytes | 5,084 bytes |
| Optional features off | 41,594 bytes | 4,788 bytes |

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

To make the widget available in documents, add a tag in `rt/src/mui_rt_widgets.c` and its row in `rt/src/mui_rt_schema.c`. The toolbox of Studio and the groups of its
**Properties** panel are in `studio/src/core/Schema.cpp`.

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
