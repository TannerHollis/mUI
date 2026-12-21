# Rendering

This chapter explains how mUI draws a screen that doesn't fit in memory, and how it sends the result without making the CPU wait. With it, you can
choose a buffer size, and find out why a screen updates slowly.

> **In this chapter:** You learn the following:
>
> - How changed areas become bands.
> - How much memory a band needs, and what a second buffer gives you.
> - What each pixel format costs.
> - How fonts and images come from flash that the CPU can't read.
> - What happens when an interrupt is lost.

## Changed areas

The library keeps a short list of rectangles that need a redraw. Each setter adds one. Before a rectangle goes on the list, the library does three
things:

1. It clips the rectangle to the display.
2. It grows the rectangle to the window rules of your display, if you set any. In the 1-bit and 4-bit formats, it also grows it to whole bytes.
3. If the rectangle overlaps one on the list, it merges the two into one that covers both.

The list holds four rectangles, and `MUI_MAX_DIRTY` changes that. When the list is full, the library merges the new rectangle with another one. The
result is always correct, but two small changes in opposite corners can then become one large area.

## Bands

A *band* is a strip of rows from one changed area. The library draws a band into a small buffer, hands it to your driver, and draws the next one. The
following figure shows the path.

![A changed area on the screen is cut into bands. Each band is drawn in a buffer, sent by flush, and confirmed by mui_display_flush_done.](figures/05-bands.svg "From a changed area to the display")

For each band, the library walks the whole tree and draws every object that touches it, from back to front. It clips everything to the band. An object that
doesn't touch the band costs a comparison and nothing more.

The picture is the same for every band size and for every changed area. That includes letters that reach outside their line, such as the tail
of a "g": the library checks each letter, and not the line, against the band.

> **Key idea:** The library redraws an area completely, from the background up. It never reads pixels back from the display, so it doesn't matter
> whether your display can be read.

### Choose a band size

The size of `memory.bands` sets the number of rows, or `band_lines` if the buffer comes from your `alloc`. The buffer holds rows of the full width, so its size follows from the pixel format. The following table shows a display
of 320 by 240 pixels.

| Format | Full picture | Band of 8 rows | Two bands of 8 rows |
| --- | ---: | ---: | ---: |
| `MONO1` | 9,600 bytes | 320 bytes | 640 bytes |
| `GRAY4` | 38,400 bytes | 1,280 bytes | 2,560 bytes |
| `GRAY8` | 76,800 bytes | 2,560 bytes | 5,120 bytes |
| `RGB565` | 153,600 bytes | 5,120 bytes | 10,240 bytes |
| `RGB888` | 230,400 bytes | 7,680 bytes | 15,360 bytes |
| `ARGB8888` | 307,200 bytes | 10,240 bytes | 20,480 bytes |

A larger band means fewer passes over the tree and fewer transfers. A smaller band saves memory. An area that is narrower than the screen gets more rows
in each band, because the buffer size is what counts.

### Use two buffers

With one buffer, the library must wait for the transfer before it draws the next band. With `double_buffer`, it draws the next band while the
last one is on its way. This helps when drawing and sending take about the same time. If the bus is much slower than the CPU, the CPU still waits for
the bus.

### Refresh in steps or at once

You can draw in two ways:

- `mui_refresh_step()` draws at most one band and returns. Call it in a main loop that has other work. It returns `true` while work remains.
- `mui_refresh()` draws everything that changed, and returns when the last transfer ends.

If a callback changes a widget while a frame is half drawn, the change can appear in the lower bands first. The library draws the area again in the next
frame, so the screen ends up correct.

### Draw into a framebuffer

If your chip has the memory, or a controller that scans a picture from RAM, set `framebuffer`. The library then draws the changed areas directly into it
and never calls `flush`. Everything else in this guide stays the same.

### Draw lines on request

A VGA or DVI monitor has no memory, and it can't wait. If the whole picture doesn't fit in your RAM, build with `MUI_USE_SCAN=1`. Your video code then asks for
whole lines, and the library draws them at that moment. The library has no driver for video hardware, and a small chip can be too slow for a full page. [Drive a display
that can't wait](../PORTING.md#drive-a-display-that-cant-wait) has the rules, the costs, and the list of what you write.

## Pixel formats

The pixel format is a build option, `MUI_FORMAT`. The following table lists the six formats.

| Format | Bits | For |
| --- | ---: | --- |
| `MUI_FMT_MONO1` | 1 | Monochrome panels |
| `MUI_FMT_GRAY4` | 4 | Displays with 16 grays |
| `MUI_FMT_GRAY8` | 8 | Displays with 256 grays |
| `MUI_FMT_RGB565` | 16 | Most color panels on a serial bus. This is the default. |
| `MUI_FMT_RGB888` | 24 | Panels that take three bytes for each pixel |
| `MUI_FMT_ARGB8888` | 32 | Framebuffers with 32-bit pixels, and the canvas of Studio |

You write every color as 8 bits each of red, green, and blue, such as `MUI_RGB(38, 139, 210)`, and the library converts it. Many serial panels expect the two bytes of an RGB565
pixel in the other order. For those, set `MUI_BYTE_SWAP` to 1.

Text and round shapes have soft edges, which the library makes by blending the shape's color with what is behind it. In the 1-bit format there is
nothing to blend, so each pixel is on or off.

## Fonts and images

A font or an image is an *asset*: a block of bytes that `mui_bake` makes from a TrueType font or a PNG file. The library draws from the block directly
and doesn't unpack it into RAM first. Each asset starts with its size, a checksum, and its pixel format. The library refuses an asset that was made for another
format, and draws nothing in its place.

```text
mui_bake font Ubuntu-Regular.ttf 14 4 ui_font ui_font.c ui_font.bin --ranges ascii,latin1 --kern
mui_bake image logo.png native rgb565 logo logo.c logo.bin
```

The first command makes a font of 14 pixels with 4 bits for each pixel. The second makes an image in the format of the display. Images can also be masks that you
tint, palette images, images with transparency, and compressed images. For the formats, see [Asset formats](../ASSETS.md).

### Assets in memory

If the CPU can address the flash that holds an asset, point the library at it:

```c
extern const uint8_t ui_font[];
static const mui_font_t font = MUI_FONT_MEM(ui_font);
```

### Assets in external storage

Some flash chips sit on a serial bus, and the CPU can't read them like memory. For those, you give the library an address and a function that
starts a read. The following figure shows how the data flows.

![External flash fills a streaming buffer with two halves, and drawing uses one half while the next is read.](figures/05-stream.svg "Reading an image from external flash")

The library reads an image in chunks of half the buffer. While it draws one half, your driver fills the other. A buffer of 512 bytes is enough to start
with. Larger buffers mean fewer transfers.

Text needs several small reads for each character. To avoid most of them, give the library a buffer for a font cache in `memory.font_cache`. As an
estimate, 2 KB holds about 30 characters of a 14-pixel font.

> **Important:** If the display and the flash share one bus, set `shared_bus`. The library then never starts a read while a band is on its way.

## Hardware help

If your chip has a 2D accelerator, such as the DMA2D of an STM32, you can give the library functions for a fill, a copy, and two kinds of blending. Each function
can return `false` to decline, and then the software does the work. Set `min_pixels` to keep tiny operations on the CPU, where they're faster.

## Lost interrupts

A transfer ends when an interrupt says so. If the interrupt never comes, a library without a timeout waits forever. Set `timeout_ms`, and give the library a
millisecond clock in `clock`. After the timeout, the library does the following:

1. It calls your `abort` function, so you can stop the DMA channel.
2. It reports `MUI_ERR_DISPLAY_TIMEOUT` or `MUI_ERR_STORAGE_TIMEOUT` to your error handler.
3. It carries on with the next band.

The lost band stays wrong on the display until something redraws it. To retry, call `mui_invalidate_all()` from the main loop.

### Worked example: how long one screen takes

Take a 320 by 240 display in RGB565 on a serial bus at 40 MHz. The whole screen is 153,600 bytes, or 1,228,800 bits. At 40 million bits each second, that is
about 31 milliseconds for the transfer alone, so the display can show at most 32 full screens each second, however fast the CPU is.

Now take a label of 60 by 20 pixels. It is 2,400 bytes, and it takes about half a millisecond. This is why the library sends only what changed, and why an animation of
a small object looks smooth where one of the whole screen doesn't.

These are times on the bus, calculated from the bus speed. mUI hasn't been timed on a board, so measure the drawing time on yours.

### What drawing costs on the CPU

The following table shows the CPU time to draw one full 320 by 240 RGB565 frame in 16-line bands.
The figures are Cortex-M0+ clock cycles for the library built with GCC 13.3, `-O2`, and the default
features. They come from an instruction simulator written for this project, which isn't in the
repository, with code and data in RAM and no wait states. Divide by your clock: at 48 MHz,
1.27 million cycles take about 27 milliseconds.

| Frame | Cycles |
| --- | ---: |
| Background only | 0.13 million |
| A typical page: 6 labels, 3 buttons, and a list box | 1.27 million |
| 10 lines of text | 2.21 million |
| An image of 116 by 150, plain / run-length compressed / 32-bit with alpha | 0.22 / 1.06 / 1.01 million |
| The plain image, streamed from external storage | 0.59 million |
| 4 panels of 130 by 90 with a radius of 12, a border of 2, and a shadow of 8 | 2.68 million |

Text, blending, and shadows cost the most. A redraw of one changed label costs a fraction of a
full frame, because only its area is drawn. Code in flash with wait states runs slower than the
table shows.

## What to remember

- Changed areas are cut into bands, and each band is drawn from the background up.
- Memory for drawing is one or two bands: `MUI_STRIDE(width) * band_lines` bytes each.
- The time for a refresh depends on the size of the changed areas.
- Set a timeout, so a lost interrupt can't stop your product.

Next, [Widgets and style](06-widgets-and-style.md) covers what you can put on the screen.
