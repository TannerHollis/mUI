<img src="studio/resources/icon/mgui-studio.svg" width="128" alt="mgui Studio icon">

# mgui

mgui is a small user interface library for microcontrollers. You build a tree of
widgets, and the library draws the parts that change. The core is C99, uses
integer math only, and is sized for small parts such as a Cortex-M0. A
header-only C++ wrapper is optional.

The project has three parts:

- **The core** draws widgets and handles input. It is all that a product needs.
- **The runtime** is optional. It builds screens from XML documents that the
  device loads when it runs, and it runs the scripts in them.
- **mgui Studio** is a desktop editor for screens. It exports C code for the
  core, or documents for the runtime.

## Features

- **No framebuffer needed.** The library draws the screen in bands, which are
  strips of rows that fit a small buffer. If you have the RAM, it can also draw
  into a framebuffer.
- **Six pixel formats.** 1-, 4-, 8-, 16-, 24-, and 32-bit pixels. You choose one
  when you build the library.
- **Transfers that don't block the CPU.** The library sends bands to the display
  and reads fonts and images from external memory by using interrupts or DMA. A
  timeout that you set recovers from a lost interrupt.
- **Hooks for 2D hardware.** You can connect fills, copies, and blends to an
  accelerator such as DMA2D.
- **Baked fonts and images.** A PC tool, `mg_bake`, converts TrueType fonts and
  PNG images, with glyph ranges, kerning, palettes, alpha, and compression.
- **Twenty-six widgets.** Label, button, image, panel, separator, progress bar,
  slider, toggle, checkbox, radio button, text field, text area, list box, combo
  box, scrollbar, scroll view, tooltip, grid, flex container, arc, spinner,
  roller, chart, dialog, tab view, and on-screen keyboard.
- **Optional modern styling.** Rounded and anti-aliased shapes, borders,
  gradients, shadows, opacity, animation, and gestures. Each one has a switch,
  and it costs nothing when it is off.

## Quick start

To build everything on Windows and run the tests, run:

```powershell
scripts\configure_and_build.bat
```

Then start the desktop simulator to see the widgets:

```powershell
out\build\release\sim\mgui_sim.exe
```

A program that uses the library looks like this in C:

```c
mg_init(&display);                          /* Your display driver. */
mg_style()->font = &my_font;                /* Set this before you create widgets. */

mg_obj_t *ok = mg_button_create(mg_screen(), "OK");
mg_obj_set_callback(ok, on_ok, NULL);

for (;;) {
    mg_tick(elapsed_ms());
    mg_refresh();
}
```

The same button in C++:

```cpp
mgui::Button ok(mgui::screen(), "OK");
auto on_ok = [](mgui::Obj, mg_event_t) { /* ... */ };
ok.on(on_ok);                               // on_ok must outlive the button.
```

To bring the library up on your hardware, see the
[porting guide](docs/PORTING.md).

## The three parts

### Core

The core is in `include/` and `src/`. Compile the `.c` files into your firmware,
and include `mgui/mgui.h`.

- [Porting guide](docs/PORTING.md): the display driver, storage, 2D hooks,
  input, and how to use each feature. It ends with a glossary.
- [Asset formats](docs/ASSETS.md): the font and image files that `mg_bake`
  writes.
- `include/mgui/mgui.h`: the reference for every function.
- `include/mgui/mg_config.h`: every build option and its default.

Things to know before you start:

- **One context calls the library.** Call every function from one place, such as
  your main loop. Only the four functions that report the end of a transfer are
  safe in an interrupt.
- **Deleting objects in callbacks is safe.** `mg_obj_delete()` hides an object
  at once and frees it after the running event handler returns.
- **Setters and getters check the widget type.** If you pass the wrong kind of
  object, a deleted object, or `NULL`, a setter does nothing and a getter
  returns a default.
- **A pointer from outside can be checked.** `mg_obj_valid()` tells you whether a
  pointer is an object that is still in the tree, without reading through it.
- **Styles are presets that you can edit.** Call `mg_style_light()`,
  `mg_style_dark()`, `mg_style_mono()`, or a preset in the colors of the mgui
  icon, `mg_style_mui_light()` or `mg_style_mui_dark()`. Give any object
  its own style. A
  1-bit build starts with the mono style.

### Runtime

The runtime is in `rt/`. It turns an XML document into a live widget tree and
runs the scripts in it. Use it when screens must change without a firmware
rebuild, or when a designer produces the screens in Studio. A firmware that
doesn't link the runtime pays nothing for it. The script engine is a fork of
TinyScript.

- [Runtime guide](docs/RUNTIME.md): how to load a document and connect it to
  your code.
- [Tags and attributes](docs/RUNTIME_TAGS.md): the elements that a document can
  hold.
- [Script language](docs/RUNTIME_LANGUAGE.md): the language, its functions, and
  events.
- [Script examples](docs/RUNTIME_EXAMPLES.md): short documents that show the
  script, from a label and a button to timers, bindings, and `store`.
- [Static export support](docs/RUNTIME_EXPORT.md): what the C export covers.
- [Compressed documents](docs/COMPRESSED_DOCUMENTS.md): the packed form of a
  document.

### Studio

mgui Studio is in `studio/`. It is a Windows desktop editor, built with Qt 6.
You draw a screen on a canvas that uses the real library, so the canvas shows
what the device draws. In Studio you can:

- Place elements with snapping, guides, a grid, and rulers, and select several
  at once.
- Align, distribute, and size a set of elements, center or fill an element in
  its parent, and copy a set with Step and Repeat. For the children of a row,
  column, or grid, the commands set the container instead.
- Edit the properties of an element in groups, with a search box, reset
  buttons, and list editors for grid tracks, dialog buttons, and tabs. The
  panel offers only what the runtime uses for the element.
- Keep your screens, fonts, images, and display settings in a `.mguiproj`
  project, and reopen it from **File > Open Recent**.

A project exports in two ways:

- A **static export** writes C code and asset files to compile into firmware.
- A **runtime export** stores the screens as documents for the runtime.

- [Studio user guide](studio/docs/GUIDE.md): how to make a project and edit a
  screen.
- [Static export](studio/EXPORT.md): the files that the export writes, and its
  limits.

## Choose features

Each feature has its own define in `mg_config.h`, and the code and RAM for a
feature disappear when you turn it off. Every define in this table is 1 by
default. Set a define to 0 on the compiler command line, for example
`-DMG_CFG_SHADOW=0` or `-DMG_USE_CHART=0`.

| Area | Features | Defines |
|---|---|---|
| Shapes and styles | Antialiasing, borders, gradients, shadows, opacity, per-object styles, button depth, focus outline, panels that draw nothing | `MG_CFG_AA`, `MG_CFG_BORDER`, `MG_CFG_GRADIENT`, `MG_CFG_SHADOW`, `MG_CFG_OPACITY`, `MG_CFG_OBJ_STYLE`, `MG_CFG_BUTTON_DEPTH`, `MG_CFG_FOCUS_OUTLINE`, `MG_CFG_PANEL_NONE` |
| Animation | Tweens, extra easing curves, color fades between states, flick scrolling | `MG_CFG_ANIM`, `MG_CFG_EASING_EXTRA`, `MG_CFG_STATE_ANIM`, `MG_CFG_KINETIC` |
| Layout | Flex rows and columns, wrapping, auto size | `MG_USE_FLEX`, `MG_CFG_FLEX_WRAP`, `MG_CFG_FLEX_AUTOSIZE` |
| Text | Letter and line spacing, kerning, text area | `MG_CFG_TEXT_SPACING`, `MG_CFG_FONT_KERNING`, `MG_USE_TEXTAREA` |
| Images | ARGB, palette, alpha, and compressed images, whole-number scaling, nine-slice | `MG_CFG_IMG_ARGB`, `MG_CFG_IMG_PALETTE`, `MG_CFG_IMG_ALPHA`, `MG_CFG_IMG_RLE`, `MG_CFG_IMG_SCALE`, `MG_CFG_IMG_NINE` |
| Input | Long press, swipe, pinch | `MG_CFG_LONG_PRESS`, `MG_CFG_SWIPE`, `MG_CFG_MULTITOUCH` |
| Widgets | Arc, spinner, roller, chart, dialog, tab view, keyboard | `MG_USE_ARC`, `MG_USE_SPINNER`, `MG_USE_ROLLER`, `MG_USE_CHART`, `MG_USE_DIALOG`, `MG_USE_TABVIEW`, `MG_USE_KEYBOARD` |

Every other widget has a `MG_USE_*` define too. The
[porting guide](docs/PORTING.md) explains how to use each feature.

## Sizes

| Build | Flash | Static RAM | Toolchain | Measured at |
|---|---|---|---|---|
| Core, every feature on | 49,400 bytes | 962 bytes | clang 22, Cortex-M0, `-Os` | Commit `3e4e1fa`, 2026-12-17 |
| Core, optional features off | 28,402 bytes | 516 bytes | clang 22, Cortex-M0, `-Os` | Commit `3e4e1fa`, 2026-12-17 |
| Runtime, two tags, and the script engine, every language feature on | 45,098 bytes | 5,072 bytes | GCC 13, Cortex-M0+, `-Os` | Commit `5d3b201` |
| Runtime, two tags, and the script engine, optional language features off | 41,698 bytes | 4,788 bytes | GCC 13, Cortex-M0+, `-Os` | Commit `5d3b201` |

The core rows are the whole library in the RGB565 format, before the linker
drops the widgets that a program doesn't use. They don't include band buffers
or objects, which the library allocates when it runs. The runtime rows don't
include the core.

To see the current numbers, run `ctest -R size -V` in the build folder. The core
checks need `clang` and `llvm-size`, and the runtime checks need
`arm-none-eabi-gcc`.

## Build and test

### Core, runtime, and simulator

You need Windows and Visual Studio with the C++ workload, which includes CMake
and Ninja.
`scripts\configure_and_build.bat` configures `out\build\release` with Ninja,
builds the library, the runtime, `mg_bake`, the simulator, and the tests, and
then runs `ctest`. It prints `BUILD_OK` when everything passes.

To use CMake directly, open a Developer PowerShell for Visual Studio, so that
`cmake` is on the path, and run:

```text
cmake -S . -B out/build/default
cmake --build out/build/default
ctest --test-dir out/build/default -C Debug
```

The default generator on Windows is Visual Studio, which builds several
configurations, so `ctest` needs `-C Debug`. With a single-configuration
generator, such as `-G Ninja`, leave `-C Debug` out.

The test suite includes these checks:

- **Behavior tests** for each of the six pixel formats, and for the runtime.
- **Golden checksums.** Each format renders a reference scene, and the test
  compares it with the value in `tests/golden/<format>.txt`. After a deliberate
  drawing change, copy the value that the failing test prints into that file.
- **Random fuzzers**, such as `tests/fuzz.c`, which use the API in random order.
  Build them with a sanitizer, such as `-fsanitize=address,undefined`, for the
  most value.
- **Size checks** for the Cortex-M0. The lean core build fails if it grows past
  `MGUI_M0_LEAN_BUDGET` bytes. The full build only reports its size, unless you
  set `MGUI_M0_BUDGET`.
- **A widget matrix.** Configure with `-DMGUI_BUILD_MATRIX=ON` to build the
  library once with each widget turned off.

`examples/baremetal` shows how to build for an Arm Cortex-M with the GNU Arm
Embedded toolchain.

### Studio

You need Windows, Visual Studio 2022 with the C++ workload, and Qt 6.5 or later
for MSVC 64-bit. From the `studio` folder, run:

```powershell
.\build.bat
```

The script builds into `out\studio`, runs the tests, and prints `STUDIO_OK`. Set
`QT_DIR` first if Qt isn't in `C:\Qt\6.9.0\msvc2022_64`. The program is
`out\studio\mgui-studio.exe`.

## Repository layout

```text
include/mgui/   mgui.h, mgui.hpp, mg_config.h
src/            core and widgets
rt/             runtime: XML parser, document loader, script engine
studio/         mgui Studio: editor, exporters, tests, user guide
tools/          mg_bake, the asset converter (runs on your PC)
sim/            SDL simulator with fake DMA and interrupts, and a runtime demo
tests/          behavior tests, golden checksums, fuzzers, size checks
examples/       a bare-metal build for an Arm Cortex-M, and runtime documents
docs/           porting guide, asset formats, runtime guides
resources/      fonts and images for the simulator and the tests
scripts/        the Windows build script
third_party/    SDL, libschrift, lodepng, mxml
```

The earlier C++ implementation is on the `master` branch.
