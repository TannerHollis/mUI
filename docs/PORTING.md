# Porting mgui to a microcontroller

Compile `src/*.c` and `src/widgets/*.c` with `include/` on the include path.
Set options with `-D` or through `MG_CONFIG_FILE` (see `include/mgui/mg_config.h`).
Build with `-ffunction-sections -fdata-sections` and link with `--gc-sections`
so that unused widgets are dropped.

## 1. Display (required)

```c
static void flush(void *ctx, const mg_rect_t *a, const uint8_t *px, uint32_t len)
{
    lcd_set_window(a->x, a->y, a->w, a->h);
    spi_dma_start(px, len);                 /* return immediately */
}
void DMA_TX_IRQHandler(void) { /* clear flag */ mg_display_flush_done(); }

mg_display_t disp = {
    .width = 320, .height = 240, .band_lines = 8,
    .double_buffer = true, .flush = flush, .idle = cpu_wfi,
};
mg_init(&disp);
```

`mg_refresh()` blocks until the screen is up to date. `mg_refresh_step()` draws
at most one band and returns, for use in a main loop. Widget changes made while
a frame is being drawn can show partly in that frame; they are redrawn in the next.

Monochrome panels with vertical "pages" (SSD1306 and similar) need the rows
converted in `flush`. Areas are always byte aligned horizontally.

## 2. External storage (optional)

```c
static void read_async(void *ctx, uint32_t addr, void *dst, uint32_t len)
{
    flash_dma_read(addr, dst, len);         /* return immediately */
}
void DMA_RX_IRQHandler(void) { /* clear flag */ mg_storage_read_done(); }

mg_storage_t st = { .read_async = read_async, .idle = cpu_wfi };
mg_storage_init(&st, 512);                  /* two 256-byte halves */
```

Images and fonts declared with `MG_IMAGE_EXT(addr)` / `MG_FONT_EXT(addr)` are
then read in chunks, one chunk ahead of the one being drawn. If flash and display
share a bus, set `shared_bus` in the display driver.

Larger buffers mean fewer transfers. Text over external storage does two small
reads per glyph (its table entry, then its pixels), so keeping fonts in internal
flash is much faster.

## 3. 2D acceleration (optional)

Fill in any of the hooks in `mg_gfx_ops_t` and call `mg_set_gfx_ops()`.

| Hook | Used for | STM32 DMA2D equivalent |
|---|---|---|
| `fill` | backgrounds, rectangles | register-to-memory |
| `copy` | images in the display format | memory-to-memory |
| `blend_mask` | text and icons | A4/A8 foreground with blending |
| `blend_argb` | translucent images | memory-to-memory with blending |
| `wait` | waiting for the above | poll or sleep until transfer complete |

A hook returns `false` to hand the operation back to software, for example when
it is too small to be worth the setup, or the mask depth is unsupported. On
parts with a data cache, clean and invalidate it inside your hooks.

The `mg_2d_*` functions can also be called on your own buffers.

## 4. Input and time

Call `mg_input_pointer`, `mg_input_key`, `mg_input_wheel` or
`mg_input_encoder` from the same context as `mg_refresh`, not from interrupts.
Call `mg_tick(elapsed_ms)` once per loop.

## 5. Assets

Build `mg_bake` on your PC, then:

```text
mg_bake font  Ubuntu-Regular.ttf 14 4 ui_font ui_font.c ui_font.bin
mg_bake image logo.png native rgb565 logo logo.c logo.bin
```

The `.c` file goes into internal flash; the `.bin` file holds the same bytes for
external flash. Fonts contain printable ASCII only. Use `rgb565swap` when
`MG_CFG_RGB565_SWAP` is 1.

## Memory

All allocation goes through `mg_set_allocator()` (stdlib `malloc` by default;
build with `MG_CFG_STDLIB_ALLOC=0` to leave it out). Set the allocator before
`mg_init`. The band buffers and stream buffer are allocated once; widgets are
allocated when created.

Desktop reference: `sim/main.cpp` implements all three hooks with fake interrupts.
