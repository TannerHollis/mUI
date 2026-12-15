# mgui

A small UI library for microcontrollers: C99 core, integer only, with an
optional header-only C++ wrapper.

- Renders in horizontal bands, so no full framebuffer is needed
- 1, 4, 8, 16, 24 or 32 bits per pixel (chosen at build time)
- Interrupt/DMA driven display output and asset streaming from external memory
- Optional hooks for a 2D accelerator
- Pre-baked bitmap fonts and images (`tools/mg_bake.c`)
- Widgets: label, button, image, panel, separator, progress bar, slider, toggle,
  checkbox, radio, text field, list box, combo box, scrollbar, tooltip, grid,
  scroll view

## Build on Windows

```powershell
scripts\configure_and_build.bat
```

```powershell
out\build\release\sim\mgui_sim.exe
```

## Use

```c
mg_style()->font = &my_font;                /* before creating widgets */
mg_obj_t *b = mg_button_create(mg_screen(), "OK");
mg_obj_set_callback(b, on_ok, NULL);
mg_refresh();
```

```cpp
mgui::Button ok(mgui::screen(), "OK");
auto on_ok = [](mgui::Obj, mg_event_t) { /* ... */ };
ok.on(on_ok);                               // on_ok must outlive the button
```

See [docs/PORTING.md](docs/PORTING.md) to bring it up on hardware.

## Layout

```text
include/mgui/   mgui.h, mgui.hpp, mg_config.h
src/            core and widgets
tools/          asset converter (runs on the PC)
sim/            SDL2 simulator with fake DMA and interrupts
tests/          behaviour tests, built once per pixel format
```

The earlier C++ implementation is in the git history.
