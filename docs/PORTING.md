# Porting mgui to a microcontroller

This guide shows how to build mgui into your firmware and connect it to your
display, storage, and 2D hardware.

Two terms appear throughout this guide:

- A **band** is a strip of full-width rows that the library draws into a small
  buffer and then sends to the display. A frame is one or more bands.
- The **main context** is the one place that calls the library, such as your
  main loop or one RTOS task. The library isn't reentrant, so call every
  function from the main context. The only functions that you can call from an
  interrupt are the four that report the end of a transfer:
  `mg_display_flush_done()`, `mg_display_flush_failed()`,
  `mg_storage_read_done()`, and `mg_storage_read_failed()`.

For the other terms, see the [glossary](#glossary).

## Build the library

1. Compile `src/*.c` and `src/widgets/*.c`, and add `include/` to the include
   path.
2. Set options with `-D` on the command line, or point `MG_CONFIG_FILE` at your
   own header. For the list of options, see `include/mgui/mg_config.h`.
3. Compile with `-ffunction-sections -fdata-sections` and link with
   `--gc-sections`, so the linker drops unused widgets.

## Connect the display

The display driver is required. It has one function that starts a transfer, and
an interrupt that reports the end of the transfer.

```c
static void flush(void *ctx, const mg_rect_t *a, const uint8_t *px, uint32_t len)
{
    lcd_set_window(a->x, a->y, a->w, a->h);
    spi_dma_start(px, len);                 /* Return immediately. */
}

void DMA_TX_IRQHandler(void)
{
    /* Clear the interrupt flag. */
    mg_display_flush_done();
}

mg_display_t disp = {
    .width = 320, .height = 240, .band_lines = 8,
    .double_buffer = true, .flush = flush, .idle = cpu_wfi,
};
mg_init(&disp);
```

Call `mg_refresh()` to draw everything that changed and wait for the last
transfer. In a main loop, call `mg_refresh_step()` instead. It draws at most one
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
set `framebuffer` to a buffer of `MG_STRIDE(width) * height` bytes. The library
then draws directly into it and never calls `flush`. Use `frame_done` to learn
that a frame is complete.

## Handle lost interrupts

A missed transfer interrupt would stop the library forever, so the display and
storage drivers have an optional timeout.

1. Give the library a millisecond counter. The counter can wrap around.
2. Set `timeout_ms` in the driver.
3. Optionally set `abort` to cancel the transfer, and install an error handler.

```c
static uint32_t now_ms(void) { return HAL_GetTick(); }
static void on_error(mg_error_t error, void *user) { log_error(error); }

mg_set_clock(now_ms);                       /* Before mg_init(). */
mg_set_error_handler(on_error, NULL);
disp.timeout_ms = 100;
disp.abort = lcd_dma_cancel;
```

When a transfer times out, the library calls `abort`, reports
`MG_ERR_DISPLAY_TIMEOUT` or `MG_ERR_STORAGE_TIMEOUT`, and carries on. The band
that was lost isn't redrawn, so call `mg_invalidate_all()` if you want to retry.
If the hardware detects an error, call `mg_display_flush_failed()` or
`mg_storage_read_failed()` instead of the matching `_done()` function. A failed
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
    mg_storage_read_done();
}

mg_storage_t st = { .read_async = read_async, .idle = cpu_wfi };
mg_storage_init(&st, 512);                  /* Two halves of 256 bytes. */
```

The library reads an image or font that you declare with `MG_IMAGE_EXT(addr)` or
`MG_FONT_EXT(addr)` in chunks. It reads one chunk ahead of the one that it
draws. If the flash and the display share a bus, set `shared_bus` in the display
driver.

Larger buffers mean fewer transfers.

### Cache fonts in RAM

Text from external storage needs small reads for each glyph. To remove nearly
all of them, give the library a font cache after `mg_init()`:

```c
static uint8_t font_ram[2048];
mg_font_cache_init(font_ram, sizeof font_ram);
```

The cache keeps font headers, glyph descriptors, and glyph bitmaps. When the
buffer is full, the library clears it and starts again, so size it for the
glyphs that your screens use. As an estimate, 2 KB holds about 30 glyphs of a
14-pixel font at 4 bits per pixel. Fonts in internal flash never use the cache.
To leave the cache out of the build, set `MG_CFG_FONT_CACHE` to 0.

Call `mg_font_cache_flush()` if the font data in storage changes.

## Connect a 2D accelerator

A 2D accelerator is optional. To use one, fill in any of the hooks in
`mg_gfx_ops_t` and call `mg_set_gfx_ops()`.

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

You can also call the `mg_2d_*` functions on your own buffers.

## Send input and time

Call `mg_input_pointer()`, `mg_input_pointer2()`, `mg_input_key()`,
`mg_input_wheel()`, and `mg_input_encoder()` from the main context, not from an
interrupt. If your touch controller or keypad raises an interrupt, store the
reading there and pass it on from the main loop. Call `mg_tick(elapsed_ms)`
once for each pass of your main loop.

## Use gestures

Three switches add gestures on top of the pointer input. Each one sends an
event to an object's callback, so you handle it like a click. The event goes to
the object under the finger. If that object has no callback, it goes to the
nearest parent that has one, so a panel with a callback can receive swipes that
start on the labels inside it.

| Define | Event | When it happens |
|---|---|---|
| `MG_CFG_LONG_PRESS` | `MG_EV_LONG_PRESS` | A press stays within `MG_CFG_TOUCH_SLOP` pixels for `MG_CFG_LONG_PRESS_MS`. |
| `MG_CFG_SWIPE` | `MG_EV_SWIPE` | A press ends after a move of `MG_CFG_SWIPE_MIN` pixels or more, at `MG_CFG_SWIPE_SPEED` pixels per second or faster. |
| `MG_CFG_MULTITOUCH` | `MG_EV_PINCH`, `MG_EV_PINCH_END` | A second finger is down. |

A long press fires once, while the finger is still down. The release after it
isn't a click, so a button doesn't do its normal action. Long press needs
`mg_tick()`, and swipe uses the clock that `mg_tick()` keeps to measure speed.

```c
static void on_event(mg_obj_t *o, mg_event_t ev, void *user)
{
    if (ev == MG_EV_SWIPE && mg_gesture()->dir == MG_SWIPE_LEFT) show_next_page();
    if (ev == MG_EV_LONG_PRESS) show_menu(o);
}
```

Read a swipe with `mg_gesture()`, inside the callback. It has the direction, the
move in pixels, and the speed in pixels per second.

For two fingers, report the second touch point with `mg_input_pointer2()`, in
the same way as the first. It does nothing until the first finger is down. When
the second finger goes down, the first press is cancelled, so neither finger
clicks or swipes. `mg_pinch()` gives the point between the fingers, their
distance, and `scale`, where 256 means the distance at the start, 512 means
twice as far, and 128 means half as far. The events go to the object under the
point between the fingers when the second finger went down. Use `scale` to
zoom an image or a chart.

## Handle events safely

An event callback can delete any object, including the object that called it.
The library hides the object at once and frees it after the outermost event
handler returns. Don't use the pointer after you delete the object.

Every widget function checks the type of the object that you pass. A call with
the wrong kind of object, with a deleted object, or with `NULL` does nothing.
To check a type yourself, call the function for that widget, such as
`mg_is_slider()`.

If a pointer comes from outside your code, for example from a script, check it
with `mg_obj_valid()` before you use it. The function tells you whether the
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
| `mg_label_text()`, `mg_button_text()` | The text. | `""` |
| `mg_textfield_text()`, `mg_textarea_text()` | The text that the user typed. | `""` |
| `mg_slider_value()`, `mg_arc_value()`, `mg_scrollbar_value()` | The value. | 0 |
| `mg_progress_value()` | The value from 0 to 100. | 0 |
| `mg_toggle_on()`, `mg_checkbox_checked()`, `mg_radio_selected()` | The state. | `false` |
| `mg_listbox_selected()`, `mg_combobox_selected()`, `mg_roller_selected()`, `mg_tabview_selected()` | The selected index. | -1 |
| `mg_obj_opacity()` | The object's own opacity. It needs `MG_CFG_OPACITY`. | 255 |

A text pointer stays valid until you set the text again or delete the widget.
Call the getters from the main context.

## Show the focus

The library draws an outline around the focused widget, and a double outline
while an encoder adjusts it. Set `MG_CFG_FOCUS_OUTLINE` to 0 for a touch-only
product.

## Choose a style

Call `mg_style_light()`, `mg_style_dark()`, or `mg_style_mono()` to apply a
preset. A preset keeps your font. The mono preset uses only black and white,
and it is the default in a 1-bit build. To change a single value, edit the
structure that `mg_style()` returns, and then call `mg_invalidate_all()`.

Two more presets use the colors of the mgui icon: cream, blue, and magenta.
`mg_style_mui_light()` is dark text on cream, and `mg_style_mui_dark()` is
cream text on a dark blue-gray. Blue is the accent, and magenta marks an object that
is hovered, focused, or pressed.

The mUI presets change with the pixel format of the build:

| Format | What you get |
|---|---|
| RGB565, RGB888, ARGB8888 | The full colors. |
| GRAY4, GRAY8 | Grays with the same brightness. Blue and magenta are the same gray, so a gray that stands apart from the accent replaces the magenta. |
| MONO1 | `mg_style_mui_light()` is the mono preset, and `mg_style_mui_dark()` is white on black. |

## Style one object

The global style applies to every object. To give an object, and the objects
inside it, a different look, make a `mg_style_t` and attach it:

```c
static mg_style_t card;

card = *mg_style();             /* start from the global style */
card.radius = 10;
card.border = 2;
card.border_color = MG_RGB(40, 90, 160);
card.gradient = true;
card.gradient_to = MG_RGB(30, 80, 150);
card.shadow = 6;                /* blur radius */
card.shadow_dy = 3;
card.shadow_alpha = 120;
mg_obj_set_style(button, &card);
```

The object keeps the pointer, so the style must stay valid. Pass `NULL` to go
back to the parent's style. The `button` and `panel` widgets draw all of these
options, and the other widgets use the colors and the radius. To draw the same
box in your own widget, call `mg_draw_box()` from its `draw` function.

A shadow draws outside the object, so it is clipped to the object's parent.
`mg_obj_set_opacity()` fades an object and everything inside it.

To group objects without drawing anything, turn off a panel's box:

```c
mg_obj_t *group = mg_panel_create(mg_screen());
mg_panel_set_box(group, false);     /* no fill, border, or shadow */
```

The panel still clips and lays out its children, and passes its style and
opacity to them. Input is the same as for any panel. This needs
`MG_CFG_PANEL_NONE`.

The lower-level calls are `mg_draw_corners()` for a separate radius in each
corner, `mg_draw_border()`, `mg_draw_gradient()`, `mg_draw_shadow()`, and
`mg_set_draw_alpha()`.

### Turn shape features off

Each feature has a switch in `mg_config.h`, so a product that doesn't use it
doesn't carry its code:

| Define | Feature | Also costs |
|---|---|---|
| `MG_CFG_AA` | Anti-aliased edges on rounded shapes and arcs. A 1-bit display never uses it. | |
| `MG_CFG_BORDER` | Borders. | |
| `MG_CFG_GRADIENT` | Vertical gradients. | |
| `MG_CFG_SHADOW` | Soft shadows. | |
| `MG_CFG_OPACITY` | Opacity for objects and drawing. | 1 byte of RAM for each object |
| `MG_CFG_OBJ_STYLE` | A style for each object. | 1 pointer of RAM for each object |
| `MG_CFG_BUTTON_DEPTH` | A light line on the top edge of a button and a dark line on the bottom edge. A pressed button moves its text down by one pixel. | |
| `MG_CFG_PANEL_NONE` | A panel that draws nothing: `mg_panel_set_box()`. | 1 byte of RAM for each panel |

Anti-aliasing and opacity blend pixels, so they are slower than a solid fill.
An accelerator hook still handles fills, but copies and blends take the
software path while the alpha is below 255.

## Animate

Call `mg_tick(ms)` once in each loop with the time since the last call. It runs
the animator, the color fades, and flick scrolling.

To animate one property of an object, call `mg_obj_animate()`:

```c
mg_obj_animate(panel, MG_PROP_X, 120, 300, MG_EASE_OUT);   /* slide to x = 120 in 300 ms */
mg_obj_animate(panel, MG_PROP_OPACITY, 0, 200, MG_EASE_LINEAR);
```

The properties are `MG_PROP_X`, `MG_PROP_Y`, `MG_PROP_WIDTH`, `MG_PROP_HEIGHT`,
and `MG_PROP_OPACITY`. The curves are `MG_EASE_LINEAR`, `MG_EASE_IN`,
`MG_EASE_OUT`, `MG_EASE_IN_OUT`, and, with `MG_CFG_EASING_EXTRA`,
`MG_EASE_OVERSHOOT` and `MG_EASE_BOUNCE`.

To animate anything else, fill in a `mg_anim_t` with a setter function:

```c
static void set_level(void *target, int32_t value) { mg_slider_set((mg_obj_t *)target, (int16_t)value); }

mg_anim_t a = { .target = slider, .set = set_level, .from = 0, .to = 100,
                .duration_ms = 500, .ease = MG_EASE_IN_OUT, .yoyo = true, .repeat = -1 };
mg_anim_start(&a);
```

A new animation replaces a running one with the same `target` and `set`.
`mg_anim_cancel(target)` stops them all, without calling `done`. Deleting an
object cancels its animations for you. `MG_CFG_ANIM_MAX` slots can run at once,
and `mg_anim_start()` returns false when they are full.

### Color fades and flick scrolling

With `MG_CFG_STATE_ANIM`, the accent color of a widget fades to the hover color
in `MG_CFG_STATE_ANIM_MS` when the pointer enters, the focus arrives, or a press
starts. If your program never calls `mg_tick()`, the color changes at once.

With `MG_CFG_KINETIC`, a scroll view and a list box keep moving after a quick
drag, and then slow down over about `MG_CFG_KINETIC_DECAY_MS`. A press stops
the motion. The content stops at its ends and doesn't bounce.

### Turn animation features off

| Define | Feature | Also costs |
|---|---|---|
| `MG_CFG_ANIM` | The animator and `mg_obj_animate()`. | About 40 bytes of RAM for each slot |
| `MG_CFG_EASING_EXTRA` | The overshoot and bounce curves. | |
| `MG_CFG_STATE_ANIM` | Color fades. It needs `MG_CFG_ANIM`. | 1 byte of RAM for each object |
| `MG_CFG_KINETIC` | Flick scrolling. | 16 bytes of RAM for each scroll view and list box |

## Lay out children with flex

`mg_flex_create()` makes a container that arranges its children in a row or a
column, in the order that you created them. Use it when sizes change at run
time, or when you want a list of controls that adapts to its contents. Use a
grid when you want fixed rows and columns.

```c
mg_obj_t *bar = mg_flex_create(screen, MG_FLEX_ROW);
mg_flex_set_gap(bar, 4);
mg_flex_set_padding(bar, 6);
mg_flex_set_align(bar, MG_FLEX_ALIGN_CENTER);          /* across the row */

mg_button_create(bar, "Back");
mg_obj_t *title = mg_label_create(bar, "Settings");
mg_flex_item(title, 1, 0, MG_FLEX_SELF_AUTO);          /* takes all the spare width */
mg_button_create(bar, "Save");
```

A container fills its parent until you set its size. Each child keeps its own
size along the main axis. `mg_flex_item()` sets three things for a child:

- **grow:** a child with a value above 0 shares the space that is left over, in
  proportion to the values, with no pixels lost to rounding.
- **margin:** the space around the child.
- **align:** an alignment for this child that overrides the container's.

When nothing grows, `mg_flex_set_justify()` spreads the children along the main
axis: `MG_FLEX_START`, `MG_FLEX_CENTER`, `MG_FLEX_END`, `MG_FLEX_SPACE_BETWEEN`,
or `MG_FLEX_SPACE_AROUND`. Hidden children take no space. A child doesn't shrink,
so use wrapping when children might not fit.

`mg_flex_set_wrap()` starts a new line when the next child doesn't fit, and
`mg_flex_set_autosize()` sizes the container to its children. A nested
container needs its own size or `autosize`, because it starts out as large as
its parent.

A flex child stores its settings in the fields that a grid uses, so flex layout
adds no RAM to an object. Don't move an object between a grid and a flex
container without calling `mg_flex_item()` or `mg_grid_place()` again.

| Define | Feature |
|---|---|
| `MG_USE_FLEX` | The flex container. |
| `MG_CFG_FLEX_WRAP` | Wrapping onto more lines. |
| `MG_CFG_FLEX_AUTOSIZE` | A container that fits its children. |

## Control text spacing and edit several lines

Set `MG_CFG_TEXT_SPACING` to 1 to adjust the space in text. A style has
`letter_spacing`, which adds pixels after every character, and `line_spacing`,
which adds pixels between lines. A label can add its own values with
`mg_label_set_spacing()`. Both values can be negative. Wrapped text doesn't
get the spacing after its last line, so a box is no taller than it needs to be.

The text functions read the spacing that is set when you call them. A widget's
`draw` function calls `mg_set_text_spacing()` before it measures or draws text,
and puts the old value back afterward. Do the same in a widget that you write.

```c
mg_style()->letter_spacing = 1;              /* every label gets 1 pixel more */
mg_label_set_spacing(title, 2, 0);           /* this label gets 3 in total */
```

`mg_text_line()` finds one wrapped line: where its characters end, where the
next line starts, and how wide it is. Use it to build your own text layout.
`mg_text_width_n()` and `mg_draw_text_n()` measure and draw the first bytes of a
string.

`mg_textarea_create()` makes a text box with several lines. It wraps at spaces,
breaks lines at Enter, and handles Backspace, Delete, the arrow keys, Home, and
End. It scrolls to keep the caret in view, and the user can scroll it with a
drag, a flick, or the wheel. A tap puts the caret at that spot.

```c
mg_obj_t *notes = mg_textarea_create(screen, 200);   /* 200 bytes of text */
mg_obj_set_size(notes, 180, 60);
mg_textarea_set_placeholder(notes, "Notes");
```

The buffer has a fixed size. A text area ignores typing that doesn't fit. It
sends `MG_EV_CHANGED` after each edit. It draws only the lines in view, and
finds the caret by walking the text, so a very long text slows down on a slow
MCU. Keep the buffer small, which also keeps the RAM small.

| Define | Feature |
|---|---|
| `MG_CFG_TEXT_SPACING` | Letter and line spacing. |
| `MG_USE_TEXTAREA` | The multi-line text area. |

## Scale and stretch images

Two switches add image features. Both draw through the same streaming path as
a plain image, so they work with images in memory and in external storage, in
bands, and with every image type.

`MG_CFG_IMG_SCALE` draws an image with each pixel repeated 2, 3, or more times
in each direction. This keeps pixel art sharp and saves flash, because you bake
a small image and show it larger. Call `mg_image_set_scale()` on an image
object, or `mg_draw_image_scaled()` in your own draw function. Scaling expands
one source row at a time into a temporary buffer from `mg_malloc()`, and a
source row in external storage must fit in the stream buffer.

`MG_CFG_IMG_NINE` draws a nine-slice, which is an image with fixed borders that
fills a box of any size. Set the four border sizes with `mg_image_set_nine()`,
then resize the object.

```c
mg_obj_t *frame = mg_image_create(screen, &frame_img);
mg_image_set_nine(frame, (mg_insets_t){ 8, 8, 8, 8 });
mg_obj_set_size(frame, 120, 60);
```

The four corners keep their size. The edges and the middle repeat, not stretch,
because the library has no smooth scaling. Draw the middle of the image as a
pattern that repeats without a seam, such as a flat color or a fine texture.
`mg_draw_image_part()` and `mg_draw_image_tiled()` are the building blocks, and
you can call them directly.

| Define | Feature |
|---|---|
| `MG_CFG_IMG_SCALE` | Whole-number scaling. |
| `MG_CFG_IMG_NINE` | Nine-slice, tiled, and part drawing. |

## Add dials, pickers, and charts

Four widgets draw round and data-driven controls. Each has its own switch.

| Widget | Define | What it does |
|---|---|---|
| Arc | `MG_USE_ARC` | A dial or progress ring. The user can drag it, or you can make it read-only. |
| Spinner | `MG_USE_SPINNER` | A busy indicator that turns while `mg_tick()` runs. |
| Roller | `MG_USE_ROLLER` | A vertical picker. Drag, scroll, or press the arrow keys. |
| Chart | `MG_USE_CHART` | A line or bar chart with up to `MG_CFG_CHART_SERIES_MAX` series. |

```c
mg_obj_t *dial = mg_arc_create(screen, 0, 100);
mg_arc_set_angles(dial, 135, 270);                    /* a gap at the bottom */
mg_arc_set_width(dial, 8);

mg_obj_t *plot = mg_chart_create(screen, 60, 1);      /* 60 points, 1 series */
mg_chart_set_range(plot, 0, 1000);
mg_chart_push(plot, 0, sample);                       /* scrolls left, like a scope */
```

Arc angles are in degrees. Zero is at the right, at 3 o'clock, and the angle
grows clockwise. The ring is drawn from integer geometry, one row at a time,
and `MG_CFG_AA` smooths its edges. On a 1-bit display the track and the value
are both black, so the user can't tell them apart. Use an arc on a display with
gray levels or color.

A chart keeps its data in RAM: 2 bytes for each point in each series. It
redraws everything when the data changes, so push values at a modest rate on a
slow MCU. A bar chart draws each series over the last one.

A roller sends `MG_EV_CHANGED` when the user picks another item, and not when
you call `mg_roller_select()`. It settles on an item with `mg_tick()`. With no
ticks, it jumps.

## Add dialogs, tabs, and a keyboard

Three more widgets are built from the ones before them, and each has its own
switch.

| Widget | Define | Needs |
|---|---|---|
| Dialog | `MG_USE_DIALOG` | The label and button widgets. |
| Tab view | `MG_USE_TABVIEW` | The panel widget. |
| Keyboard | `MG_USE_KEYBOARD` | Nothing else. |

A widget turns itself off if the widgets it needs are off.

`mg_dialog_create()` opens a message box in the middle of the screen, as a popup.
It copies your text, so the strings don't need to last. A button press sends
`MG_EV_CLICKED` and then deletes the dialog, so read `mg_dialog_choice()` inside
the callback. Esc and a tap outside the box close it too. When `mg_tick()` runs,
that sends the same event with a choice of -1, and the dialog deletes itself.

```c
static void on_answer(mg_obj_t *d, mg_event_t ev, void *user)
{
    if (ev == MG_EV_CLICKED && mg_dialog_choice(d) == 1) save();
}

static const char *const buttons[] = { "Cancel", "Save" };
mg_obj_t *d = mg_dialog_create("Quit", "Save your changes?", buttons, 2);
mg_obj_set_callback(d, on_answer, NULL);
```

`mg_tabview_create()` makes a row of tabs. `mg_tabview_add()` adds a tab and
returns its page, a panel that fills the space under the tabs. Put your widgets
on the page. Only the selected page is visible, and the tab view sends
`MG_EV_CHANGED` when the user picks a tab, but not when you call
`mg_tabview_select()`. A tab view holds `MG_CFG_TABS_MAX` tabs, and you can't
remove a tab.

`mg_keyboard_create()` draws letters, a shift key, digits and symbols,
Backspace, and Enter. It sends its keys with `mg_input_key()` to whatever has the
focus, and it doesn't take the focus, so a text field keeps it while the user
types. Shift applies to one letter. Size the keyboard with `mg_obj_set_size()`,
and it scales its keys to fit.

## Prepare assets

Build `mg_bake` on your PC, and then run it:

```text
mg_bake font  Ubuntu-Regular.ttf 14 4 ui_font ui_font.c ui_font.bin --ranges ascii,latin1 --kern
mg_bake image logo.png native rgb565 logo logo.c logo.bin
mg_bake image icon.png p4 rgb565 icon icon.c icon.bin --rle
```

Put the `.c` file in internal flash. The `.bin` file holds the same bytes for
external flash. Use `rgb565swap` when `MG_CFG_RGB565_SWAP` is 1. The tool also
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
mg_bake pack assets.txt assets.bin assets.h --align 256 --base 0x00000000
```

The header `assets.h` defines `MG_ASSET_<NAME>_ADDR`, `MG_ASSET_<NAME>_SIZE`,
and `MG_ASSETS_TOTAL_SIZE`. Call `mg_asset_verify()` on each asset at start-up
to check its CRC. See [asset formats](ASSETS.md) for the file layout.

## Draw text

`mg_draw_text_box()` draws text in a box with an alignment and a wrap mode:
`MG_WRAP_NONE`, `MG_WRAP_ELLIPSIS`, or `MG_WRAP_WORDS`. A label can use it
through `mg_label_set_wrap()`. You can set the color of a label with
`mg_label_set_color()`, and the font of any text widget with
`mg_obj_set_font()`. The row height of lists and fields still follows the
style's font.

## Manage memory

All allocation goes through `mg_set_allocator()`. By default the library uses
the standard `malloc`, and you can leave that out by building with
`MG_CFG_STDLIB_ALLOC=0`. Set the allocator before you call `mg_init()`.

The library allocates the band buffers and the stream buffer once. It allocates
a widget when you create it. A constructor returns `NULL` and reports
`MG_ERR_NO_MEMORY` when an allocation fails. It leaves nothing behind: no
object, no child object, and no allocated memory. A setter that needs memory,
such as `mg_label_set_text()`, keeps the old value when the allocation fails.
So after any failure the screen is still valid, and you can free memory and
try again.

Drawing needs short-lived memory for a compressed image, a scaled image, and
the palette of an image in external storage. If that allocation fails, the
library skips the image for that refresh and reports the error.

## See a reference implementation

`sim/main.cpp` implements the display, storage, and 2D hooks with fake
interrupts on a desktop.
`examples/baremetal` builds the library for an Arm Cortex-M with the GNU Arm
Embedded toolchain.

## Glossary

The core, the runtime, and Studio use these terms in the same way.

| Term | Meaning |
|---|---|
| Accelerator hook | A function that you supply in `mg_gfx_ops_t`, so that 2D hardware does a fill, a copy, or a blend. |
| Asset | A font or an image that `mg_bake` converted for the library. |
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
