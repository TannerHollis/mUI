# mgui

mgui is a small user interface library for microcontrollers. The core is C99
and uses integer math only. A header-only C++ wrapper is optional.

Key features:

- Draws the screen in horizontal bands, so you don't need a full framebuffer.
- Supports 1-, 4-, 8-, 16-, 24-, and 32-bit pixels. You choose the format when
  you build the library.
- Sends bands to the display and reads assets from external memory by using
  interrupts or DMA.
- Calls optional hooks that you can connect to a 2D accelerator.
- Draws pre-baked bitmap fonts and images, including palette, alpha, and
  compressed images, with glyph ranges and kerning. A PC tool, `tools/mg_bake.c`,
  produces them.
- Includes these widgets: label, button, image, panel, separator, progress bar,
  slider, toggle, checkbox, radio button, text field, list box, combo box,
  scroll bar, tooltip, grid, and scroll view.
- Recovers from a lost transfer interrupt by using timeouts that you control.

## Choose features

Each feature has its own define in `mg_config.h`, and the code and RAM for a
feature disappear when you turn it off. Set a define to 0 on the compiler command
line, for example `-DMG_CFG_SHADOW=0` or `-DMG_USE_CHART=0`.

| Area | Features | Defines |
|---|---|---|
| Shapes and styles | Borders, gradients, shadows, opacity, antialiasing, per-object styles, button depth | `MG_CFG_BORDER`, `MG_CFG_GRADIENT`, `MG_CFG_SHADOW`, `MG_CFG_OPACITY`, `MG_CFG_AA`, `MG_CFG_OBJ_STYLE`, `MG_CFG_BUTTON_DEPTH` |
| Animation | Tweens, easing curves, state transitions, kinetic scrolling | `MG_CFG_ANIM`, `MG_CFG_EASING_EXTRA`, `MG_CFG_STATE_ANIM`, `MG_CFG_KINETIC` |
| Layout | Flex rows and columns, wrapping, auto size | `MG_USE_FLEX`, `MG_CFG_FLEX_WRAP`, `MG_CFG_FLEX_AUTOSIZE` |
| Text | Letter spacing, multiline text, text area | `MG_CFG_TEXT_SPACING`, `MG_USE_TEXTAREA` |
| Images | Scaling, nine-slice stretching | `MG_CFG_IMG_SCALE`, `MG_CFG_IMG_NINE` |
| Input | Long press, swipe, pinch | `MG_CFG_LONG_PRESS`, `MG_CFG_SWIPE`, `MG_CFG_MULTITOUCH` |
| Widgets | Arc, spinner, roller, chart, dialog, tab view, keyboard | `MG_USE_ARC`, `MG_USE_SPINNER`, `MG_USE_ROLLER`, `MG_USE_CHART`, `MG_USE_DIALOG`, `MG_USE_TABVIEW`, `MG_USE_KEYBOARD` |

A Cortex-M0 build with every feature on takes about 49 KB of flash. With the
optional features off, it takes about 28 KB. Run `ctest -R size_m0 -V` to see the
current numbers. [Porting guide](docs/PORTING.md) explains how to use each feature.

## Build on Windows

To build the library, tools, simulator, and tests, and then run the tests, run:

```powershell
scripts\configure_and_build.bat
```

To start the desktop simulator, run:

```powershell
out\build\release\sim\mgui_sim.exe
```

## Use the library

In C:

```c
mg_style()->font = &my_font;                /* Set this before you create widgets. */
mg_obj_t *b = mg_button_create(mg_screen(), "OK");
mg_obj_set_callback(b, on_ok, NULL);
mg_refresh();
```

In C++:

```cpp
mgui::Button ok(mgui::screen(), "OK");
auto on_ok = [](mgui::Obj, mg_event_t) { /* ... */ };
ok.on(on_ok);                               // on_ok must outlive the button.
```

To bring the library up on your hardware, see [Porting mgui](docs/PORTING.md).

## Things to know

- **Deleting objects in callbacks is safe.** `mg_obj_delete()` hides an object
  at once and frees it after the running event handler returns.
- **A pointer from outside can be checked.** `mg_obj_valid()` tells you whether a
  pointer is an object that is still in the tree. It is safe for a stale or
  made-up pointer, and it treats an object that you deleted as invalid at once.
- **Setters check the widget type.** If you pass the wrong kind of object, the
  call does nothing. Use `mg_is_slider()` and the matching functions for other
  widgets to check a type yourself.
- **Objects can have their own style.** Borders, gradients, shadows, per-corner
  radii, and opacity are options, each behind a `MG_CFG_*` switch.
- **Styles are presets.** Call `mg_style_light()`, `mg_style_dark()`, or
  `mg_style_mono()`. A 1-bit build starts with the mono style.
- **Transfers can time out.** If you set `timeout_ms` in a driver, the library
  gives up on a lost transfer, reports it to your error handler, and carries on.

## Serve documents at run time

The core is small and statically linked. For products with room to spare, the
runtime in `rt/` builds a widget tree from an XML document, and it is the
foundation for serving applications dynamically, with scripts embedded in the document. The script engine is a fork of
TinyScript that adds strings and C-style arrays, and it links to about 41 KB of flash. See [the runtime guide](docs/RUNTIME.md).

## Run the tests

`scripts\configure_and_build.bat` builds everything and runs `ctest`. The test
suite includes these checks:

- **Behavior tests** for each of the six pixel formats.
- **Golden checksums.** Each format renders a reference scene, and the test
  compares it with the value in `tests/golden/<format>.txt`. After a deliberate
  drawing change, copy the value that the failing test prints into that file.
- **A random fuzzer**, `tests/fuzz.c`, which uses the API in random order. Build
  it with a sanitizer, such as `-fsanitize=address,undefined`, for the most
  value.
- **A size check** for the Cortex-M0. It needs `clang` and `llvm-size`, and it
  fails if the library grows past `MGUI_M0_BUDGET` bytes.
- **A widget matrix.** Configure with `-DMGUI_BUILD_MATRIX=ON` to build the
  library once with each widget turned off.

`examples/baremetal` shows how to build for an Arm Cortex-M with the GNU Arm
Embedded toolchain. It builds and links with GNU Arm Embedded 13.3, and the
library compiles clean there with `-Wall -Wextra -Wconversion -Wshadow -Wpedantic`.

## Repository layout

```text
include/mgui/   mgui.h, mgui.hpp, mg_config.h
src/            core and widgets
tools/          asset converter (runs on your PC)
sim/            SDL2 simulator with fake DMA and interrupts
tests/          behavior tests, golden checksums, fuzzer, size check
examples/       a bare-metal build for an Arm Cortex-M
rt/             XML parser and widget builder for documents loaded at run time
docs/           porting guide, asset formats, runtime guide
```

The earlier C++ implementation is in the git history.
