# mgui Host Contract

`mgui` is a software UI renderer. It paints into an RGB framebuffer and does **not** open windows, poll OS input, or link SDL.

## Responsibilities

| Layer | Owns |
|-------|------|
| **mgui** | Component tree, layout, fonts/images, `Window::Render` → `ImgRGB*` |
| **Host** | Display surface, frame loop, mapping OS events → `MouseEvent` / `KeyboardEvent` |

## Frame loop (typical)

1. Build a `mgui::Components::Window` and attach layouts/widgets.
2. Map host mouse/keyboard into `mgui::MouseEvent` / `mgui::KeyboardEvent` and call `window.SendEvent(...)`.
3. Call `ImgRGB* frame = window.Render(timeSeconds)`.
4. Present `frame->data` (RGB8, row-major, size `frame->size`) to the display.
5. Sleep / vsync as needed.

## Events

- Coordinates are in window pixel space (origin top-left).
- `KeyboardEvent::key` carries printable ASCII when available.
- `KeyboardEvent::keyCode` carries the host key code (`8` = backspace for `TextField`).
- Nested hit-testing is handled inside mgui; the host only injects top-level events on the `Window`.

## Desktop reference

See `apps/sdl_demo/sdl_host.*` for an SDL2 host helper that initializes a window, converts events, and blits the framebuffer.
