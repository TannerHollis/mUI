# mini-gui (mgui)

`mgui` is a small software UI renderer: a retained component tree that paints into an RGB framebuffer. It is intended for lightweight / embedded-friendly UI drawing; desktop display and input are provided by host applications.

## Layout

```text
include/mgui/          Public mgui headers
src/mgui/              Core renderer implementation
src/mgui_builder/      Optional XML UI builder (stub)
apps/sdl_demo/         Desktop demo host (SDL2)
resources/             Fonts and sample assets
third_party/           Vendored dependencies (SDL, mxml, lodepng, libschrift)
```

## Build (Windows / Visual Studio CMake)

From a Developer Command Prompt (or Visual Studio CMake):

```powershell
cmake --preset x64-debug
cmake --build --preset x64-debug
```

Or use the helper script:

```powershell
scripts\configure_and_build.bat
```

Run the demo from its output directory so `resources/` resolves:

```powershell
cd out\build\x64-debug\apps\sdl_demo
.\mini-gui.exe
```

The SDL demo is a live component showcase (`TextLabel`, `Checkbox`, vertical/horizontal `Scrollbar`, nested `Grid`). `Layouts::Scrollable` is not shown because it is still a stub.

## CMake options

- `MGUI_BUILD_SDL_DEMO` (default `ON`) — build the SDL desktop demo and vendored SDL2
- `MGUI_BUILD_BUILDER` (default `ON`) — build the XML builder library

## Notes

- The library itself does not depend on SDL. SDL is only used by `apps/sdl_demo`.
- Public includes use `#include <mgui/mgui.h>`.
- This directory is the intended git repository root for the project.
