# Port mUI to your board

A port connects mUI to a display, an input device, and a clock. This chapter gives the order of the work and the checks after each step. The
[porting guide](../PORTING.md) has the details of each driver field and each feature.

> **In this chapter:** You learn the following:
>
> - What you write, and what the library does.
> - In which order to bring up a board, and how to see that a step works.
> - How to choose the size of the buffers.
> - Where to look when something is wrong.

> **Important:** mUI compiles for the Cortex-M0 and the Cortex-M0+, and its tests pass on a PC. No physical board has run it yet. The steps in this chapter
> come from the interface and from the simulator. Expect to check more than you would with a library that has products behind it.

## What you write

The following figure shows both directions of the interface. The library calls the functions on the left, and you call the ones on the right.

![The library calls flush, read_async, and the 2D hooks. You call mui_input_pointer, mui_tick, and mui_refresh_step. Interrupts call only the functions that report the end of a transfer.](figures/11-port.svg "The interface between mUI and your firmware")

Only one function is required: `flush`, which starts a transfer to the display. Add the rest when you need it.

## Step 1: Compile the library

Do the following in your firmware project:

1. Add `src/*.c` and `src/widgets/*.c` to your build.
2. Add `include/` to the include path.
3. Choose the pixel format, for example with `-DMUI_CFG_FORMAT=MUI_FMT_RGB565`.
4. Compile with `-ffunction-sections -fdata-sections`, and link with `--gc-sections`, so the linker drops widgets that you don't use.

**Check:** the firmware links, and its size is close to the [sizes in chapter 6](06-widgets-and-style.md#sizes) or below them.

[`examples/baremetal`](../../examples/baremetal/main.c) does this for a Cortex-M0+ with the GNU Arm toolchain. It links without a startup file, so it shows the build and doesn't
run as it is.

## Step 2: Send pixels without mUI

Before you blame the library, show that your display code works. Fill the screen with red, then green, then blue, with your own code and a
transfer that the CPU waits for.

**Check:** three solid colors. If red and blue are swapped, change the color order in the registers of the display controller.

## Step 3: Connect `flush` and wait in it

Start with the slow version. It waits for the transfer, so no interrupt is involved yet:

```c
static void flush(void *ctx, const mui_rect_t *a, const uint8_t *px, uint32_t len)
{
    (void)ctx;
    lcd_set_window(a->x, a->y, a->w, a->h);
    spi_write(px, len);                     /* Your function. It waits. */
    mui_display_flush_done();
}
```

Then draw one label:

```c
mui_display_t display = { 0 };
display.width = 320;
display.height = 240;
display.band_lines = 8;
display.flush = flush;
if (!mui_init(&display)) error();

mui_style()->font = &my_font;
mui_obj_set_pos(mui_label_create(mui_screen(), "Hello"), 20, 20);
mui_refresh();
```

**Check:** the text is readable and in the right place. If the colors are wrong but the shapes are right, set `MUI_CFG_RGB565_SWAP` to 1.

For a monitor or a panel without its own memory, skip `flush`, and read [Drive a display that can't wait](../PORTING.md#drive-a-display-that-cant-wait).

## Step 4: Use the interrupt

Replace the waiting transfer with a DMA transfer that returns at once. Call `mui_display_flush_done()` from the interrupt that reports its end. Use `mui_refresh_step()` in
the main loop:

```c
for (;;) {
    read_touch();                           /* calls mui_input_pointer() */
    mui_tick(elapsed_ms());
    mui_refresh_step();
}
```

The buffer stays valid until you call `mui_display_flush_done()`, so don't call it when the DMA has only handed the last byte to the serial port, if your port still shifts it out
and you change the chip select in the interrupt.

Now set a timeout, so that a lost interrupt can't stop the screen. Call `mui_set_clock()` before `mui_init()`, and set `timeout_ms` in the driver.

**Check:** disconnect the interrupt on purpose. Your error handler reports `MUI_ERR_DISPLAY_TIMEOUT`, and the main loop keeps running.

## Step 5: Connect input

Report the touch position whenever it changes, and report the release too. Scale the raw values of the touch controller to pixels first.

```c
mui_input_pointer(x, y, pressed);
```

If your product has keys or an encoder, call `mui_input_key()` or `mui_input_encoder()`. Read the hardware in the main loop. If it raises an interrupt, store the
reading there, and report it from the loop.

**Check:** a button changes its color while you hold it, and its callback runs when you let go over it.

## Step 6: Add external flash

Do this step only if your fonts and images don't fit in memory that the CPU can address. Write `read_async`, call `mui_storage_read_done()` from the interrupt, and
install the driver after `mui_init()`:

```c
mui_storage_t storage = { 0 };
storage.read_async = read_async;
static uint8_t storage_buf[512];
mui_storage_init(&storage, storage_buf, sizeof storage_buf);
```

Pass NULL in place of the buffer to take it from the allocator instead.

If the flash and the display share a bus, set `shared_bus` in the display driver.

**Check:** call `mui_asset_verify()` for each asset at the start. It compares the checksum, so it finds a wrong address, a damaged file, and a
read that delivers wrong bytes.

## Step 7: Add an accelerator

Do this step last, because the library works without it. Fill in one hook at a time, starting with `fill`. Return `false` for anything that your hardware doesn't handle.

**Check:** the screen looks the same with and without the hook. On a chip with a data cache, a difference in a few pixels often means that the hook doesn't clean or invalidate the
cache.

## Choose the buffer sizes

The following table gives a start for a 320 by 240 display in RGB565, for three amounts of RAM.

| RAM for drawing | `band_lines` | `double_buffer` | Buffers |
| --- | ---: | --- | ---: |
| Little | 4 | `false` | 2,560 bytes |
| Moderate | 8 | `true` | 10,240 bytes |
| Plenty | 24 | `true` | 30,720 bytes |

These are sizes to start from, not measured results. Change one value at a time, and measure on your board.

Add the objects to the sum. A screen with 30 objects needs 30 times 48 bytes, the fields of each widget, and the texts. To learn the exact number, count the bytes in
your own allocator.

## When something is wrong

The following table lists symptoms and the first thing to check.

| What you see | Check |
| --- | --- |
| Nothing on the display | That `mui_init()` returned `true`, and that `flush` runs. |
| One band, and then nothing | That the interrupt calls `mui_display_flush_done()`. |
| Widgets but no text | That you set a font, and that `mui_bake` made it with this version of the library. |
| Right shapes, wrong colors | `MUI_CFG_RGB565_SWAP`, and the color order of the display. |
| An image is missing | That its format matches the build. Call `mui_asset_verify()`. |
| Rows shifted or torn at the edges | The window rules of the controller: `x_align` and `y_align`. |
| A horizontal tear in motion | That `frame_start` waits for the tearing-effect line. |
| Taps land in the wrong place | The scaling and the axes of the touch controller. |
| Rare crashes | That no interrupt or second task calls the library. |
| A text or a widget disappears at random | That the error handler reports `MUI_ERR_NO_MEMORY`. |

## Add the runtime

If your device loads compiled screens, add `rt/src/*.c`, and `rt/sc/mui_sc_vm.c` and `rt/sc/mui_rt_sc.c` if your screens have scripts, and register the tags that your screens use. [Choose what to
link](../RUNTIME.md#choose-what-to-link) shows how, and [The two outputs](10-two-outputs.md) lists what each kind of export needs.

## What to remember

- Bring up one step at a time, and check each one before you go on.
- Start with a transfer that waits, and switch to the interrupt when the picture is right.
- Set a timeout and an error handler in every product.

Next, [Build, test, and extend](12-build-test-extend.md) is for work on mUI itself.
