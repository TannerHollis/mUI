# Porting mUI to a microcontroller

This guide shows how to build mUI into your firmware and connect it to your
display, storage, and 2D hardware.

Two terms appear throughout this guide:

- A **band** is a strip of full-width rows that the library draws into a small
  buffer and then sends to the display. A frame is one or more bands.
- The **main context** is the one place that calls the library, such as your
  main loop or one RTOS task. The library isn't reentrant, so call every
  function from the main context. The only functions that you can call from an
  interrupt are the four that report the end of a transfer:
  `mui_display_flush_done()`, `mui_display_flush_failed()`,
  `mui_storage_read_done()`, and `mui_storage_read_failed()`. Video output is
  different, and [has its own rules](#who-can-call-what).

For the other terms, see the [glossary](#glossary).

## Build the library

1. Compile `src/*.c` and `src/widgets/*.c`, and add `include/` to the include
   path.
2. Set options with `-D` on the command line, or point `MUI_CONFIG_FILE` at your
   own header. For the list of options, see `include/mui/mui_config.h`.
3. Compile with `-ffunction-sections -fdata-sections` and link with
   `--gc-sections`, so the linker drops unused widgets.

## Connect the display

The display driver is required. It has one function that starts a transfer, and
an interrupt that reports the end of the transfer.

```c
static void flush(void *ctx, const mui_rect_t *a, const uint8_t *px, uint32_t len)
{
    lcd_set_window(a->x, a->y, a->w, a->h);
    spi_dma_start(px, len);                 /* Return immediately. */
}

void DMA_TX_IRQHandler(void)
{
    /* Clear the interrupt flag. */
    mui_display_flush_done();
}

mui_display_t disp = {
    .width = 320, .height = 240, .band_lines = 8,
    .double_buffer = true, .flush = flush, .idle = cpu_wfi,
};
mui_init(&disp);
```

Call `mui_refresh()` to draw everything that changed and wait for the last
transfer. In a main loop, call `mui_refresh_step()` instead. It draws at most one
band and returns.

If you change a widget while the library draws a frame, the change can appear
partly in that frame. The library redraws it in the next frame.

Monochrome panels with vertical pages, such as the SSD1306, need the rows
converted in `flush`. The library always sends areas that are byte aligned
horizontally.

### Match your controller's window rules

Some controllers accept only windows that start and end on a multiple of a
number of pixels. Set `x_align` and `y_align` to those multiples, for example
`y_align = 8` for an SSD1306. The library grows every window to match, and
keeps each band aligned. Use powers of two, and set `band_lines` to at least
`y_align`.

### Synchronize with the panel

Set `frame_start` to wait for the vertical blank or the tearing-effect line. The
library calls it before the first band of each frame, and it can block. Set
`frame_done` to run code after the last band reaches the display, for example to
swap buffers.

### Draw into a framebuffer

If your MCU has enough RAM, or a display controller that scans a framebuffer,
set `framebuffer` to a buffer of `MUI_STRIDE(width) * height` bytes. The library
then draws directly into it and never calls `flush`. Use `frame_done` to learn
that a frame is complete.

## Drive a display that can't wait

A VGA or DVI monitor and a bare RGB panel have no memory. They need every pixel
at a fixed time, again for every frame. You have two ways to feed them:

- **A framebuffer.** If the whole picture fits in RAM, [draw into a
  framebuffer](#draw-into-a-framebuffer), and let your video hardware read it.
  Choose this way whenever you have the memory, because drawing then has no
  deadline.
- **Lines on request.** If the picture doesn't fit, build with
  `MUI_CFG_SCAN=1`. Your video code then asks the library for lines shortly
  before the display needs them.

The rest of this section is about the second way. mUI has no driver for any
video hardware. It draws the lines, and you write the code that sends them.

### What you implement

1. **The signal.** Set up the sync pulses and the pixel clock with the hardware
   of your chip, such as PIO and DMA, or LTDC.
2. **The buffers.** Allocate at least two slices. A slice is a group of whole
   lines, `MUI_STRIDE(width)` bytes for each line, aligned to 4 bytes. The
   hardware sends one slice while the library draws the next.
3. **The video code.** Write a loop on a second core, or an interrupt, that calls
   `mui_scan_begin()`, `mui_scan_lines()`, and `mui_scan_end()` for each frame.
4. **The clock of the frame.** Know which line the display shows now, so that the
   video code can tell when a slice is late.
5. **A color for lines that you don't have.** Send it when a frame can't start,
   or when a slice is late.
6. **The conversion.** If your hardware needs another pixel layout, or each line
   or pixel twice, do that while you send. The library draws in the build's
   format, and at the width that you give it.
7. **The work buffer.** If the screen has compressed or scaled images, provide
   `work`. It holds one decoded row of the image, and one row of the visible part
   at its scaled width. For a transparent image, add one byte for each pixel.

### Start, and change objects

Use `mui_scan_init()` in place of `mui_init()`, and don't call `mui_refresh()`.
The application holds the objects until the first `mui_scan_unlock()`.

```c
static uint32_t work[512];

mui_scan_t scan = {
    .width = 320, .height = 240, .work = work, .work_size = sizeof work,
};
mui_scan_init(&scan);
build_screen();
mui_scan_unlock();
start_video();                          /* Yours. */

for (;;) {
    if (mui_scan_lock()) {
        read_touch();                   /* Calls mui_input_pointer(). */
        mui_tick(elapsed_ms());
        mui_scan_unlock();
    }
    other_work();
}
```

Collect your input and your data first, and then take the lock. While you hold
it, no frame can start.

### Draw the lines

The names without `mui_` in the following example are yours:

```c
enum { SLICE = 8 };

void video_loop(void)                   /* On the second core, for example. */
{
    for (;;) {
        bool ok = false;
        wait_until_first_line_is_near();    /* Near the end of the blanking. */
        while (!ok && !first_slice_is_due()) ok = mui_scan_begin();

        for (int y = 0; y < HEIGHT; y += SLICE) {
            void *slice = wait_for_free_slice();
            if (slice_is_late(y)) skip_slice(y);
            else if (ok && mui_scan_lines(y, SLICE, slice)) send_slice(y, slice);
            else send_color(y);
        }
        if (ok) mui_scan_end();
    }
}
```

The time between `mui_scan_end()` and the next `mui_scan_begin()` is all that
the application gets. If you call `mui_scan_begin()` as soon as the blanking
starts, `mui_scan_lock()` might never succeed.

### Who can call what

The application and the video code take turns with the objects. Nothing waits in
either direction, so neither can block the other.

| Who | Can call | When |
| --- | --- | --- |
| Application | Every function, except the three for video | Between a `mui_scan_lock()` that returned `true` and `mui_scan_unlock()` |
| Video code | `mui_scan_lines()` | Between a `mui_scan_begin()` that returned `true` and `mui_scan_end()` |

The following rules also apply:

- **A single context on each side.** Make the video calls from one interrupt, or
  from one loop. Two slices can't be drawn at the same time.
- **Both cores must see the same memory.** On a chip where each core has its own
  data cache, put the objects and the library's variables in memory that isn't
  cached.
- **Your own code runs there too.** The `draw` functions of your widgets, the
  accelerator hooks, and the error handler for `MUI_ERR_NO_MEMORY` run in the
  video code. A `draw` function must not change an object.
- **Give the video code a stack** as large as the one that drawing had in your
  main loop. Drawing calls itself for each level of children.
- **Drawing never uses your allocator.** It takes memory from `work` only. If that
  is too small, the image is missing, and the error handler gets
  `MUI_ERR_NO_MEMORY`.
- **Keep fonts and images in memory that the CPU can read.** For [external
  storage](#connect-external-storage), the library waits until each read ends,
  and the display doesn't wait. No test covers that combination.

If an object changes while the application doesn't hold the lock, the error
handler gets `MUI_ERR_NOT_LOCKED`. The check finds changes that redraw something.
It doesn't find every mistake.

### Keep each frame consistent

`mui_scan_unlock()` finishes the layout, and nothing can change between
`mui_scan_begin()` and `mui_scan_end()`. Every line of a frame therefore shows the
same state, and a change appears in the next frame as a whole.

The library draws every line of every frame, also when nothing changed. Changed
areas have no meaning here.

### Handle a late slice

The library doesn't know where the display is, so it can't tell that a slice is
late. Your video code decides, and these are the rules:

- **You can skip lines.** Each call stands alone, so ask next for a slice that can
  still arrive in time. The frame stays consistent, and only the skipped lines are
  wrong on the display.
- **You can't interrupt a call.** `mui_scan_lines()` returns when the slice is
  complete. Make slices shorter if you need to react sooner.
- **You can ask for a line again,** for example to show each line twice. It costs
  the full time again, so keep the slice and send it twice when you can.
- **If `mui_scan_begin()` fails until the first line is due,** the application held
  the lock for too long. The frame has no picture. Count these frames during
  development, and do less work under the lock.

### Check that it's fast enough

Work out the time for one line from your video mode. For example, a 640 by 480
picture at 60 Hz takes 31.8 microseconds for a line. At 125 MHz that is 3,970
clock cycles, or 7,940 if you show each of 240 lines twice.

The following table shows what one line costs for a page with six labels, four
buttons, and a list, in RGB565:

| Lines in a slice | 640 by 480: average | 640 by 480: worst slice | 320 by 240: average | 320 by 240: worst slice |
| ---: | ---: | ---: | ---: | ---: |
| 1 | 15,982 | 117,839 | 25,660 | 117,432 |
| 2 | 9,813 | 75,746 | 15,670 | 75,335 |
| 4 | 6,722 | 50,915 | 10,638 | 50,502 |
| 8 | 5,214 | 39,383 | 8,226 | 38,969 |
| 16 | 4,591 | 29,120 | 7,289 | 28,518 |

The numbers are Cortex-M0+ clock cycles for each line. They come from a simulator
that ran the compiled library at commit `c04747d`, built with GCC 13 and `-O2`. They assume that code and
data are in RAM without wait states, and that nothing else runs. They weren't
measured on a chip, and flash makes a real one slower.

The table leads to these conclusions:

- **Draw in slices, not single lines.** The library visits every object for each
  call, and a slice shares that work.
- **One Cortex-M0+ at 125 MHz is too slow for this page** at 640 by 480, and it has
  almost nothing to spare at 320 by 240. Use a faster chip or clock, a simpler
  page, or a framebuffer.
- **Text costs the most.** The rows of the display that have a lot of text take
  several times the average. Slices that wait in a queue cover short peaks, and a
  long peak needs less text on those rows.

Compressed images have a trap. A line needs the rows above it, so the library
remembers where it stopped in two images. If more than two compressed images
share a line, raise `MUI_CFG_SCAN_RLE`, or store them without `--rle`. Band drawing
keeps the same stops, so each band continues where the last one stopped.
`MUI_CFG_RLE_STOPS=0` turns that off for band drawing and saves its RAM.

To find the expensive lines of your own page, put it in `tests/bench_scan.c` in
place of the test scene. It prints times for your PC, which tell you which lines
are slow, and not how slow they are on your chip.

### Know what it costs

With every feature on, `MUI_CFG_SCAN` adds 1,290 bytes of flash and 177 bytes of
RAM on a Cortex-M0. When it's off, it adds nothing.

## Handle lost interrupts

A missed transfer interrupt would stop the library forever, so the display and
storage drivers have an optional timeout.

1. Give the library a millisecond counter. The counter can wrap around.
2. Set `timeout_ms` in the driver.
3. Optionally set `abort` to cancel the transfer, and install an error handler.

```c
static uint32_t now_ms(void) { return HAL_GetTick(); }
static void on_error(mui_error_t error, void *user) { log_error(error); }

mui_set_clock(now_ms);                      /* Before mui_init(). */
mui_set_error_handler(on_error, NULL);
disp.timeout_ms = 100;
disp.abort = lcd_dma_cancel;
```

When a transfer times out, the library calls `abort`, reports
`MUI_ERR_DISPLAY_TIMEOUT` or `MUI_ERR_STORAGE_TIMEOUT`, and carries on. The band
that was lost isn't redrawn, so call `mui_invalidate_all()` if you want to retry.
If the hardware detects an error, call `mui_display_flush_failed()` or
`mui_storage_read_failed()` instead of the matching `_done()` function. A failed
read leaves zeros in the buffer, so a damaged image doesn't show random data.

The handler runs in the context that called into the library, never in an
interrupt. Don't draw from the handler.

## Connect external storage

External storage is optional. Use it when fonts and images don't fit in the
memory that the CPU can address.

```c
static void read_async(void *ctx, uint32_t addr, void *dst, uint32_t len)
{
    flash_dma_read(addr, dst, len);         /* Return immediately. */
}

void DMA_RX_IRQHandler(void)
{
    /* Clear the interrupt flag. */
    mui_storage_read_done();
}

mui_storage_t st = { .read_async = read_async, .idle = cpu_wfi };
static uint8_t st_buf[512];
mui_storage_init(&st, st_buf, sizeof st_buf); /* Two halves of 256 bytes. */
```

Give the buffer, as here, or pass NULL to take it from the allocator.

The library reads an image or font that you declare with `MUI_IMAGE_EXT(addr)` or
`MUI_FONT_EXT(addr)` in chunks. It reads one chunk ahead of the one that it
draws. If the flash and the display share a bus, set `shared_bus` in the display
driver.

Larger buffers mean fewer transfers.

### Cache fonts in RAM

Text from external storage needs small reads for each glyph. To remove nearly
all of them, give the library a font cache after `mui_init()`:

```c
static uint8_t font_ram[2048];
mui_font_cache_init(font_ram, sizeof font_ram);
```

The cache keeps font headers, glyph descriptors, and glyph bitmaps. When the
buffer is full, the library clears it and starts again, so size it for the
glyphs that your screens use. As an estimate, 2 KB holds about 30 glyphs of a
14-pixel font at 4 bits per pixel. Fonts in internal flash never use the cache.
To leave the cache out of the build, set `MUI_CFG_FONT_CACHE` to 0.

Call `mui_font_cache_flush()` if the font data in storage changes.

## Connect a 2D accelerator

A 2D accelerator is optional. To use one, fill in any of the hooks in
`mui_gfx_ops_t` and call `mui_set_gfx_ops()`.

| Hook | Used for | STM32 DMA2D equivalent |
|---|---|---|
| `fill` | Backgrounds and rectangles | Register to memory |
| `copy` | Images in the display format | Memory to memory |
| `blend_mask` | Text and icons | A4 or A8 foreground with blending |
| `blend_argb` | Translucent images | Memory to memory with blending |
| `wait` | Waiting for the hooks above | Poll or sleep until the transfer ends |

A hook returns `false` to hand the operation back to software, for example
when the mask depth isn't supported. On parts with a data cache, clean and
invalidate the cache inside your hooks.

You can also call the `mui_2d_*` functions on your own buffers.

## Send input and time

Call `mui_input_pointer()`, `mui_input_pointer2()`, `mui_input_key()`,
`mui_input_wheel()`, and `mui_input_encoder()` from the main context, not from an
interrupt. If your touch controller or keypad raises an interrupt, store the
reading there and pass it on from the main loop. Call `mui_tick(elapsed_ms)`
once for each pass of your main loop.

## Use gestures

Three switches add gestures on top of the pointer input. Each one sends an
event to an object's callback, so you handle it like a click. The event goes to
the object under the finger. If that object has no callback, it goes to the
nearest parent that has one, so a panel with a callback can receive swipes that
start on the labels inside it.

| Define | Event | When it happens |
|---|---|---|
| `MUI_CFG_LONG_PRESS` | `MUI_EV_LONG_PRESS` | A press stays within `MUI_CFG_TOUCH_SLOP` pixels for `MUI_CFG_LONG_PRESS_MS`. |
| `MUI_CFG_SWIPE` | `MUI_EV_SWIPE` | A press ends after a move of `MUI_CFG_SWIPE_MIN` pixels or more, at `MUI_CFG_SWIPE_SPEED` pixels per second or faster. |
| `MUI_CFG_MULTITOUCH` | `MUI_EV_PINCH`, `MUI_EV_PINCH_END` | A second finger is down. |

A long press fires once, while the finger is still down. The release after it
isn't a click, so a button doesn't do its normal action. Long press needs
`mui_tick()`, and swipe uses the clock that `mui_tick()` keeps to measure speed.

```c
static void on_event(mui_obj_t *o, mui_event_t ev, void *user)
{
    if (ev == MUI_EV_SWIPE && mui_gesture()->dir == MUI_SWIPE_LEFT) show_next_page();
    if (ev == MUI_EV_LONG_PRESS) show_menu(o);
}
```

Read a swipe with `mui_gesture()`, inside the callback. It has the direction, the
move in pixels, and the speed in pixels per second.

For two fingers, report the second touch point with `mui_input_pointer2()`, in
the same way as the first. It does nothing until the first finger is down. When
the second finger goes down, the first press is cancelled, so neither finger
clicks or swipes. `mui_pinch()` gives the point between the fingers, their
distance, and `scale`, where 256 means the distance at the start, 512 means
twice as far, and 128 means half as far. The events go to the object under the
point between the fingers when the second finger went down. Use `scale` to
zoom an image or a chart.

### Touches and clicks

Three switches decide where a touch goes. Each one adds code but no setup:

| Define | What it does | Also costs |
|---|---|---|
| `MUI_CFG_TOUCH_THROUGH` | A touch passes an object that only shows something, and reaches what is under it. | 1 byte of RAM for each object, which usually fits in padding |
| `MUI_CFG_CLICK_UP` | A click also goes to the parents of the object. | |
| `MUI_CFG_SLIDE_OFF` | A button stops looking pressed while the finger is outside it. | |

**Touches pass through** labels, images, progress bars, separators, spinners,
charts, flex and grid containers, and panels without a box. An object with a
callback keeps its touches. To decide for one object, call
`mui_obj_set_touch()`:

```c
mui_obj_set_touch(photo, MUI_TOUCH_BLOCK);  /* nothing under the photo reacts */
mui_obj_set_touch(tint, MUI_TOUCH_PASS);    /* the panel only tints what is under it */
```

`MUI_TOUCH_PASS` doesn't apply to the children, so a button inside the panel
still works. In a widget of your own, set `through` in the `mui_class_t` if it
only shows something.

**Clicks go up** from the object to the screen, and each parent with a callback
receives `MUI_EV_CLICKED`. One callback can therefore serve a whole list:

```c
static void on_row(mui_obj_t *row, mui_event_t ev, void *user)
{
    if (ev != MUI_EV_CLICKED) return;
    if (mui_event_source() == delete_button) remove_row(row);
    else open_row(row);
    mui_event_stop();           /* the list around the row doesn't hear it */
}
```

- `mui_event_source()` returns the object that the user clicked, or `NULL` if a
  callback deleted it.
- `mui_event_stop()` keeps the click from the parents that haven't received it.
- A tap on an object that takes no input, such as a label or a panel, is also a
  click. A drag, a long press, and a tap on a disabled object aren't.
- Only clicks go up. A slider's `MUI_EV_CHANGED` stays with the slider, so it
  can't look like a page change of the tab view around it.
- Clicks inside a dialog stay there, because a click on a dialog means a choice.

## Handle events safely

An event callback can delete any object, including the object that called it.
The library hides the object at once and frees it after the outermost event
handler returns. Don't use the pointer after you delete the object.

Every widget function checks the type of the object that you pass. A call with
the wrong kind of object, with a deleted object, or with `NULL` does nothing.
To check a type yourself, call the function for that widget, such as
`mui_is_slider()`.

If a pointer comes from outside your code, for example from a script, check it
with `mui_obj_valid()` before you use it. The function tells you whether the
pointer is an object that is still in the tree. It never reads through the
pointer, so a stale or made-up value is safe to pass, and it treats an object
that you deleted as invalid at once. It walks the whole tree, so don't call it
for every object in every frame.

## Read values back

Each widget that holds a value has a getter, so your code doesn't need a copy
of the state. A getter returns a default when you pass the wrong kind of
object, a deleted object, or `NULL`.

| Getter | Returns | Default |
|---|---|---|
| `mui_label_text()`, `mui_button_text()` | The text. | `""` |
| `mui_textfield_text()`, `mui_textarea_text()` | The text that the user typed. | `""` |
| `mui_slider_value()`, `mui_arc_value()`, `mui_scrollbar_value()` | The value. | 0 |
| `mui_progress_value()` | The value from 0 to 100. | 0 |
| `mui_toggle_on()`, `mui_checkbox_checked()`, `mui_radio_selected()` | The state. | `false` |
| `mui_listbox_selected()`, `mui_combobox_selected()`, `mui_roller_selected()`, `mui_tabview_selected()` | The selected index. | -1 |
| `mui_obj_opacity()` | The object's own opacity. It needs `MUI_CFG_OPACITY`. | 255 |

A text pointer stays valid until you set the text again or delete the widget.
Call the getters from the main context.

## Show the focus

The library draws an outline around the focused widget, and a double outline
while an encoder adjusts it. Set `MUI_CFG_FOCUS_OUTLINE` to 0 for a touch-only
product.

## Choose a style

Call `mui_style_light()`, `mui_style_dark()`, or `mui_style_mono()` to apply a
preset. A preset keeps your font. The mono preset uses only black and white,
and it is the default in a 1-bit build. To change a single value, edit the
structure that `mui_style()` returns, and then call `mui_invalidate_all()`.

Two more presets use the colors of the mUI icon: cream, blue, and magenta.
`mui_style_mui_light()` is dark text on cream, and `mui_style_mui_dark()` is
cream text on a dark blue-gray. Blue is the accent, and magenta marks an object that
is hovered, focused, or pressed.

The mUI presets change with the pixel format of the build:

| Format | What you get |
|---|---|
| RGB565, RGB888, ARGB8888 | The full colors. |
| GRAY4, GRAY8 | Grays with the same brightness. Blue and magenta are the same gray, so a gray that stands apart from the accent replaces the magenta. |
| MONO1 | `mui_style_mui_light()` is the mono preset, and `mui_style_mui_dark()` is white on black. |

## Style one object

The global style applies to every object. To give an object, and the objects
inside it, a different look, make a `mui_style_t` and attach it:

```c
static mui_style_t card;

card = *mui_style();            /* start from the global style */
card.radius = 10;
card.border = 2;
card.border_color = MUI_RGB(40, 90, 160);
card.gradient = true;
card.gradient_to = MUI_RGB(30, 80, 150);
card.shadow = 6;                /* blur radius */
card.shadow_dy = 3;
card.shadow_alpha = 120;
mui_obj_set_style(button, &card);
```

The object keeps the pointer, so the style must stay valid. Pass `NULL` to go
back to the parent's style. The `button` and `panel` widgets draw all of these
options, and the other widgets use the colors and the radius. To draw the same
box in your own widget, call `mui_draw_box()` from its `draw` function.

A shadow draws outside the object, so it is clipped to the object's parent.
`mui_obj_set_opacity()` fades an object and everything inside it.

To group objects without drawing anything, turn off a panel's box:

```c
mui_obj_t *group = mui_panel_create(mui_screen());
mui_panel_set_box(group, false);    /* no fill, border, or shadow */
```

The panel still clips and lays out its children, and passes its style and
opacity to them. A touch passes through the panel, but not through its children. This needs
`MUI_CFG_PANEL_NONE`.

The lower-level calls are `mui_draw_corners()` for a separate radius in each
corner, `mui_draw_border()`, `mui_draw_gradient()`, `mui_draw_shadow()`, and
`mui_set_draw_alpha()`.

### Turn shape features off

Each feature has a switch in `mui_config.h`, so a product that doesn't use it
doesn't carry its code:

| Define | Feature | Also costs |
|---|---|---|
| `MUI_CFG_AA` | Anti-aliased edges on rounded shapes and arcs. A 1-bit display never uses it. | |
| `MUI_CFG_BORDER` | Borders. | |
| `MUI_CFG_GRADIENT` | Vertical gradients. | |
| `MUI_CFG_SHADOW` | Soft shadows. | |
| `MUI_CFG_OPACITY` | Opacity for objects and drawing. | 1 byte of RAM for each object |
| `MUI_CFG_OBJ_STYLE` | A style for each object. | 1 pointer of RAM for each object |
| `MUI_CFG_BUTTON_DEPTH` | A light line on the top edge of a button and a dark line on the bottom edge. A pressed button moves its text down by one pixel. | |
| `MUI_CFG_PANEL_NONE` | A panel that draws nothing: `mui_panel_set_box()`. | 1 byte of RAM for each panel |

Anti-aliasing and opacity blend pixels, so they are slower than a solid fill.
An accelerator hook still handles fills, but copies and blends take the
software path while the alpha is below 255.

## Animate

Call `mui_tick(ms)` once in each loop with the time since the last call. It runs
the animator, the color fades, and flick scrolling.

To animate one property of an object, call `mui_obj_animate()`:

```c
mui_obj_animate(panel, MUI_PROP_X, 120, 300, MUI_EASE_OUT); /* slide to x = 120 in 300 ms */
mui_obj_animate(panel, MUI_PROP_OPACITY, 0, 200, MUI_EASE_LINEAR);
```

The properties are `MUI_PROP_X`, `MUI_PROP_Y`, `MUI_PROP_WIDTH`, `MUI_PROP_HEIGHT`,
and `MUI_PROP_OPACITY`. The curves are `MUI_EASE_LINEAR`, `MUI_EASE_IN`,
`MUI_EASE_OUT`, `MUI_EASE_IN_OUT`, and, with `MUI_CFG_EASING_EXTRA`,
`MUI_EASE_OVERSHOOT` and `MUI_EASE_BOUNCE`.

To animate anything else, fill in a `mui_anim_t` with a setter function:

```c
static void set_level(void *target, int32_t value) { mui_slider_set((mui_obj_t *)target, (int16_t)value); }

mui_anim_t a = { .target = slider, .set = set_level, .from = 0, .to = 100,
                 .duration_ms = 500, .ease = MUI_EASE_IN_OUT, .yoyo = true, .repeat = -1 };
mui_anim_start(&a);
```

A new animation replaces a running one with the same `target` and `set`.
`mui_anim_cancel(target)` stops them all, without calling `done`. Deleting an
object cancels its animations for you. `MUI_CFG_ANIM_MAX` slots can run at once,
and `mui_anim_start()` returns false when they are full.

### Color fades and flick scrolling

With `MUI_CFG_STATE_ANIM`, the accent color of a widget fades to the hover color
in `MUI_CFG_STATE_ANIM_MS` when the pointer enters, the focus arrives, or a press
starts. If your program never calls `mui_tick()`, the color changes at once.

With `MUI_CFG_KINETIC`, a scroll view and a list box keep moving after a quick
drag, and then slow down over about `MUI_CFG_KINETIC_DECAY_MS`. A press stops
the motion.

With `MUI_CFG_BOUNCE`, the content can go past its first and last line. A drag
past an end moves it at half the speed, up to a third of the visible height, and
then it springs back. Content that fits doesn't move. While it bounces,
`mui_scrollview_offset()` can return a value below 0 or past the last offset.
Flick scrolling and the bounce are vertical only.

### Turn animation features off

| Define | Feature | Also costs |
|---|---|---|
| `MUI_CFG_ANIM` | The animator and `mui_obj_animate()`. | About 40 bytes of RAM for each slot |
| `MUI_CFG_EASING_EXTRA` | The overshoot and bounce curves. | |
| `MUI_CFG_STATE_ANIM` | Color fades. It needs `MUI_CFG_ANIM`. | 1 byte of RAM for each object |
| `MUI_CFG_KINETIC` | Flick scrolling. | 16 bytes of RAM for each scroll view and list box |
| `MUI_CFG_BOUNCE` | The bounce at the ends. It needs `MUI_CFG_KINETIC`. | |

## Lay out children with flex

`mui_flex_create()` makes a container that arranges its children in a row or a
column, in the order that you created them. Use it when sizes change at run
time, or when you want a list of controls that adapts to its contents. Use a
grid when you want fixed rows and columns.

```c
mui_obj_t *bar = mui_flex_create(screen, MUI_FLEX_ROW);
mui_flex_set_gap(bar, 4);
mui_flex_set_padding(bar, 6);
mui_flex_set_align(bar, MUI_FLEX_ALIGN_CENTER);        /* across the row */

mui_button_create(bar, "Back");
mui_obj_t *title = mui_label_create(bar, "Settings");
mui_flex_item(title, 1, 0, MUI_FLEX_SELF_AUTO);        /* takes all the spare width */
mui_button_create(bar, "Save");
```

A container fills its parent until you set its size. Each child keeps its own
size along the main axis. `mui_flex_item()` sets three things for a child:

- **grow:** a child with a value above 0 shares the space that is left over, in
  proportion to the values, with no pixels lost to rounding.
- **margin:** the space around the child.
- **align:** an alignment for this child that overrides the container's.

When nothing grows, `mui_flex_set_justify()` spreads the children along the main
axis: `MUI_FLEX_START`, `MUI_FLEX_CENTER`, `MUI_FLEX_END`, `MUI_FLEX_SPACE_BETWEEN`,
or `MUI_FLEX_SPACE_AROUND`. Hidden children take no space. A child doesn't shrink,
so use wrapping when children might not fit.

`mui_flex_set_wrap()` starts a new line when the next child doesn't fit, and
`mui_flex_set_autosize()` sizes the container to its children. A nested
container needs its own size or `autosize`, because it starts out as large as
its parent.

A flex child stores its settings in the fields that a grid uses, so flex layout
adds no RAM to an object. Don't move an object between a grid and a flex
container without calling `mui_flex_item()` or `mui_grid_place()` again.

| Define | Feature |
|---|---|
| `MUI_USE_FLEX` | The flex container. |
| `MUI_CFG_FLEX_WRAP` | Wrapping onto more lines. |
| `MUI_CFG_FLEX_AUTOSIZE` | A container that fits its children. |

## Control text spacing and edit several lines

Set `MUI_CFG_TEXT_SPACING` to 1 to adjust the space in text. A style has
`letter_spacing`, which adds pixels after every character, and `line_spacing`,
which adds pixels between lines. A label can add its own values with
`mui_label_set_spacing()`. Both values can be negative. Wrapped text doesn't
get the spacing after its last line, so a box is no taller than it needs to be.

The text functions read the spacing that is set when you call them. A widget's
`draw` function calls `mui_set_text_spacing()` before it measures or draws text,
and puts the old value back afterward. Do the same in a widget that you write.

```c
mui_style()->letter_spacing = 1;             /* every label gets 1 pixel more */
mui_label_set_spacing(title, 2, 0);          /* this label gets 3 in total */
```

`mui_text_line()` finds one wrapped line: where its characters end, where the
next line starts, and how wide it is. Use it to build your own text layout.
`mui_text_width_n()` and `mui_draw_text_n()` measure and draw the first bytes of a
string.

`mui_textarea_create()` makes a text box with several lines. It wraps at spaces,
breaks lines at Enter, and handles Backspace, Delete, the arrow keys, Home, and
End. It scrolls to keep the caret in view, and the user can scroll it with a
drag, a flick, or the wheel. A tap puts the caret at that spot.

```c
mui_obj_t *notes = mui_textarea_create(screen, 200); /* 200 bytes of text */
mui_obj_set_size(notes, 180, 60);
mui_textarea_set_placeholder(notes, "Notes");
```

The buffer has a fixed size. A text area ignores typing that doesn't fit. It
sends `MUI_EV_CHANGED` after each edit. It draws only the lines in view, and
finds the caret by walking the text, so a very long text slows down on a slow
MCU. Keep the buffer small, which also keeps the RAM small.

| Define | Feature |
|---|---|
| `MUI_CFG_TEXT_SPACING` | Letter and line spacing. |
| `MUI_USE_TEXTAREA` | The multi-line text area. |

## Scale and stretch images

Two switches add image features. Both draw through the same streaming path as
a plain image, so they work with images in memory and in external storage, in
bands, and with every image type.

`MUI_CFG_IMG_SCALE` draws an image with each pixel repeated 2, 3, or more times
in each direction. This keeps pixel art sharp and saves flash, because you bake
a small image and show it larger. Call `mui_image_set_scale()` on an image
object, or `mui_draw_image_scaled()` in your own draw function. Scaling expands
one source row at a time into a temporary buffer from `mui_malloc()`, and a
source row in external storage must fit in the stream buffer.

`MUI_CFG_IMG_NINE` draws a nine-slice, which is an image with fixed borders that
fills a box of any size. Set the four border sizes with `mui_image_set_nine()`,
then resize the object.

```c
mui_obj_t *frame = mui_image_create(screen, &frame_img);
mui_image_set_nine(frame, (mui_insets_t){ 8, 8, 8, 8 });
mui_obj_set_size(frame, 120, 60);
```

The four corners keep their size. The edges and the middle repeat, not stretch,
because the library has no smooth scaling. Draw the middle of the image as a
pattern that repeats without a seam, such as a flat color or a fine texture.
`mui_draw_image_part()` and `mui_draw_image_tiled()` are the building blocks, and
you can call them directly.

| Define | Feature |
|---|---|
| `MUI_CFG_IMG_SCALE` | Whole-number scaling. |
| `MUI_CFG_IMG_NINE` | Nine-slice, tiled, and part drawing. |
| `MUI_CFG_IMG_WORK` | Images draw with the `work` buffer of `mui_display_t`. Video output always does. |

## Add dials, pickers, and charts

Four widgets draw round and data-driven controls. Each has its own switch.

| Widget | Define | What it does |
|---|---|---|
| Arc | `MUI_USE_ARC` | A dial or progress ring. The user can drag it, or you can make it read-only. |
| Spinner | `MUI_USE_SPINNER` | A busy indicator that turns while `mui_tick()` runs. |
| Roller | `MUI_USE_ROLLER` | A vertical picker. Drag, scroll, or press the arrow keys. |
| Chart | `MUI_USE_CHART` | A line or bar chart with up to `MUI_CFG_CHART_SERIES_MAX` series. |

```c
mui_obj_t *dial = mui_arc_create(screen, 0, 100);
mui_arc_set_angles(dial, 135, 270);                   /* a gap at the bottom */
mui_arc_set_width(dial, 8);

mui_obj_t *plot = mui_chart_create(screen, 60, 1);    /* 60 points, 1 series */
mui_chart_set_range(plot, 0, 1000);
mui_chart_push(plot, 0, sample);                      /* scrolls left, like a scope */
```

Arc angles are in degrees. Zero is at the right, at 3 o'clock, and the angle
grows clockwise. The ring is drawn from integer geometry, one row at a time,
and `MUI_CFG_AA` smooths its edges. On a 1-bit display the track and the value
are both black, so the user can't tell them apart. Use an arc on a display with
gray levels or color.

A chart keeps its data in RAM: 2 bytes for each point in each series. It
redraws everything when the data changes, so push values at a modest rate on a
slow MCU. A bar chart draws each series over the last one.

A roller sends `MUI_EV_CHANGED` when the user picks another item, and not when
you call `mui_roller_select()`. It settles on an item with `mui_tick()`. With no
ticks, it jumps.

## Add dialogs, tabs, and a keyboard

Three more widgets are built from the ones before them, and each has its own
switch.

| Widget | Define | Needs |
|---|---|---|
| Dialog | `MUI_USE_DIALOG` | The label and button widgets. |
| Tab view | `MUI_USE_TABVIEW` | The panel widget. |
| Keyboard | `MUI_USE_KEYBOARD` | Nothing else. |

A widget turns itself off if the widgets it needs are off.

`mui_dialog_create()` opens a message box in the middle of the screen, as a popup.
It copies your text, so the strings don't need to last. A button press sends
`MUI_EV_CLICKED` and then deletes the dialog, so read `mui_dialog_choice()` inside
the callback. Esc and a tap outside the box close it too. When `mui_tick()` runs,
that sends the same event with a choice of -1, and the dialog deletes itself.

```c
static void on_answer(mui_obj_t *d, mui_event_t ev, void *user)
{
    if (ev == MUI_EV_CLICKED && mui_dialog_choice(d) == 1) save();
}

static const char *const buttons[] = { "Cancel", "Save" };
mui_obj_t *d = mui_dialog_create("Quit", "Save your changes?", buttons, 2);
mui_obj_set_callback(d, on_answer, NULL);
```

`mui_tabview_create()` makes a row of tabs. `mui_tabview_add()` adds a tab and
returns its page, a panel that fills the space under the tabs. Put your widgets
on the page. Only the selected page is visible, and the tab view sends
`MUI_EV_CHANGED` when the user picks a tab, but not when you call
`mui_tabview_select()`. A tab view holds `MUI_CFG_TABS_MAX` tabs, and you can't
remove a tab.

`mui_keyboard_create()` draws letters, a shift key, digits and symbols,
Backspace, and Enter. It sends its keys with `mui_input_key()` to whatever has the
focus, and it doesn't take the focus, so a text field keeps it while the user
types. Shift applies to one letter. Size the keyboard with `mui_obj_set_size()`,
and it scales its keys to fit.

## Prepare assets

Build `mui_bake` on your PC, and then run it:

```text
mui_bake font Ubuntu-Regular.ttf 14 4 ui_font ui_font.c ui_font.bin --ranges ascii,latin1 --kern
mui_bake image logo.png native rgb565 logo logo.c logo.bin
mui_bake image icon.png p4 rgb565 icon icon.c icon.bin --rle
```

Put the `.c` file in internal flash. The `.bin` file holds the same bytes for
external flash. Use `rgb565swap` when `MUI_CFG_RGB565_SWAP` is 1. The tool also
accepts these options:

- `--ranges` selects glyphs: `ascii`, `latin1`, and hex ranges such as
  `0xE000-0xE0FF`.
- `--kern` adds kerning pairs.
- `--rle` compresses an image.
- Image types are `native`, `native-alpha`, `argb`, `a1` to `a8`, and `p1` to
  `p8`. The `p` types are palette images.

To place several assets in one external flash image, list them in a manifest,
one `name file.bin` pair on each line, and pack them:

```text
mui_bake pack assets.txt assets.bin assets.h --align 256 --base 0x00000000
```

The header `assets.h` defines `MUI_ASSET_<NAME>_ADDR`, `MUI_ASSET_<NAME>_SIZE`,
and `MUI_ASSETS_TOTAL_SIZE`. Call `mui_asset_verify()` on each asset at start-up
to check its CRC. See [asset formats](ASSETS.md) for the file layout.

## Draw text

`mui_draw_text_box()` draws text in a box with an alignment and a wrap mode:
`MUI_WRAP_NONE`, `MUI_WRAP_ELLIPSIS`, or `MUI_WRAP_WORDS`. A label can use it
through `mui_label_set_wrap()`. You can set the color of a label with
`mui_label_set_color()`, and the font of any text widget with
`mui_obj_set_font()`. The row height of lists and fields still follows the
style's font.

## Manage memory

All allocation goes through one allocator, which learns the kind of each
allocation (`MUI_MEM_SCREEN`, `_IMAGE`, `_DISPLAY`, or `_STORAGE`). A buffer
that you give never reaches it: the band buffers in `mui_display_t.bands`, the
storage buffer in `mui_storage_init()`, and the image rows in
`mui_display_t.work`. With the runtime, `MUI_RT_MEM_PROFILE` makes each feature
static or allocated: call `mui_rt_mem_setup()` before `mui_init()`, and
`mui_rt_set_heap()` if a feature allocates. Without the runtime, call
`mui_set_allocator()`, or build with `MUI_CFG_STDLIB_ALLOC=1` for `malloc()`.
[Memory](guide/04-core.md#memory) compares them.

The library allocates the band buffers and the stream buffer once. It allocates
a widget when you create it. A constructor returns `NULL` and reports
`MUI_ERR_NO_MEMORY` when an allocation fails. It leaves nothing behind: no
object, no child object, and no allocated memory. A setter that needs memory,
such as `mui_label_set_text()`, keeps the old value when the allocation fails.
So after any failure the screen is still valid, and you can free memory and
try again.

Drawing needs short-lived memory for a compressed image, a scaled image, and
the palette of an image in external storage. Give `mui_display_t` a `work`
buffer and `work_size`, and that memory comes from it, so your allocator
doesn't depend on your images. It needs what the largest image takes in one
draw: a decoded row for a compressed image, a row of `(w + 2) × n` pixels for an
image scaled by `n`, and 4 bytes for each color of a palette in storage. Each
piece rounds up to 8 bytes. [Memory](guide/04-core.md#memory) has the exact
rules. Video output always needs `mui_scan_t.work`. Without a work buffer it comes from the
allocator. If either has no room, the library skips the image for that refresh
and reports the error. `MUI_CFG_IMG_WORK=0` leaves the work buffer out of band
drawing.

## See a reference implementation

`sim/main.cpp` implements the display, storage, and 2D hooks with fake
interrupts on a desktop.
`examples/baremetal` builds the library for an Arm Cortex-M with the GNU Arm
Embedded toolchain.

## Glossary

The core, the runtime, and Studio use these terms in the same way.

| Term | Meaning |
|---|---|
| Accelerator hook | A function that you supply in `mui_gfx_ops_t`, so that 2D hardware does a fill, a copy, or a blend. |
| Asset | A font or an image that `mui_bake` converted for the library. |
| Band | A strip of full-width rows that the library draws into a buffer and sends to the display. |
| Callback | The function that receives an object's events. |
| Document | A screen in the stored form that the runtime loads. See the [runtime guide](RUNTIME.md). |
| Element | One item in a document, such as `<button>`. The runtime makes an object from it. |
| Main context | The one place that calls the library, such as your main loop. |
| Object | A node in the tree that the library draws. Every widget is an object. |
| Popup | An object that draws above everything and receives input first. |
| Screen | The root object, which has the size of the display. In Studio, a screen is also the file that you edit. |
| Static export | C code that Studio writes for a screen, which calls the C API in this guide. |
| Style | The colors, radius, font, and shape options that widgets draw with. |
| Tag | The name of an element, such as `button`. |
| Widget | A kind of object, such as a button or a slider. |
