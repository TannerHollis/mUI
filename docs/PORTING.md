# Porting mgui to a microcontroller

This guide shows how to build mgui into your firmware and connect it to your
display, storage, and 2D hardware.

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

Larger buffers mean fewer transfers. Text from external storage needs two small
reads for each glyph, so keep fonts in internal flash when you can.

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

Call `mg_input_pointer()`, `mg_input_key()`, `mg_input_wheel()`, and
`mg_input_encoder()` from the same context as `mg_refresh()`, not from an
interrupt. Call `mg_tick(elapsed_ms)` once for each pass of your main loop.

## Handle events safely

An event callback can delete any object, including the object that called it.
The library hides the object at once and frees it after the outermost event
handler returns. Don't use the pointer after you delete the object.

Every widget function checks the type of the object that you pass. A call with
the wrong kind of object, with a deleted object, or with `NULL` does nothing.
To check a type yourself, call the function for that widget, such as
`mg_is_slider()`.

## Choose a style

Call `mg_style_light()`, `mg_style_dark()`, or `mg_style_mono()` to apply a
preset. A preset keeps your font. The mono preset uses only black and white,
and it is the default in a 1-bit build. To change a single value, edit the
structure that `mg_style()` returns, and then call `mg_invalidate_all()`.

## Prepare assets

Build `mg_bake` on your PC, and then run it:

```text
mg_bake font  Ubuntu-Regular.ttf 14 4 ui_font ui_font.c ui_font.bin
mg_bake image logo.png native rgb565 logo logo.c logo.bin
```

Put the `.c` file in internal flash. The `.bin` file holds the same bytes for
external flash. Fonts contain printable ASCII only. Use `rgb565swap` when
`MG_CFG_RGB565_SWAP` is 1.

## Manage memory

All allocation goes through `mg_set_allocator()`. By default the library uses
the standard `malloc`, and you can leave that out by building with
`MG_CFG_STDLIB_ALLOC=0`. Set the allocator before you call `mg_init()`.

The library allocates the band buffers and the stream buffer once. It allocates
a widget when you create it. A constructor returns `NULL` and reports
`MG_ERR_NO_MEMORY` when an allocation fails.

## See a reference implementation

`sim/main.cpp` implements the display, storage, and 2D hooks with fake
interrupts on a desktop.
