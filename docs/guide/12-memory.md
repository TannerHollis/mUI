# Memory

You give mUI its memory once, when you start it. This chapter shows how, how much to give, and what happens when it runs out.

> **In this chapter:** You learn the following:
>
> - How to use fixed buffers, a heap, or both.
> - What each buffer is for.
> - How to find the right sizes.
> - What the library does when memory runs out.

## Two ways to give memory

All of it goes into the structure that you pass to `mui_begin()`. For each purpose, there is one rule: **if you give a buffer, the library uses it. If you don't, it
calls your `alloc` function.**

**With fixed buffers**, nothing is allocated, and you know the RAM when you build:

```c
static uint32_t screen_ram[1024];                       /* 4 KB for the widgets */
static uint32_t band_ram[MUI_BAND_BYTES(320, 8) / 4];   /* 8 lines of the display */

const mui_config_t config = {
    .width = 320, .height = 240, .flush = flush,
    .memory.screen = MUI_MEM(screen_ram),
    .memory.bands = MUI_MEM(band_ram),
};
if (!mui_begin(&config)) error();
```

**With a heap**, you give two functions instead, such as those of your real-time operating system:

```c
const mui_config_t config = {
    .width = 320, .height = 240, .flush = flush,
    .alloc = pvPortMalloc, .free = vPortFree,
};
if (!mui_begin(&config)) error();
```

You can mix the two. For example, give a buffer for the display lines, which must be in memory that the DMA can read, and let the widgets come from the heap.

The library never calls `malloc()` by itself. If it needs memory and you gave neither a buffer nor `alloc`, `mui_begin()` returns false, or the widget
isn't created.

> **Important:** The structure can go away after the call, but the buffers must stay. Make them `static` or global.

## What each buffer is for

The first two are always needed. The others depend on what you use.

| Buffer | What goes into it | When you need it |
| --- | --- | --- |
| `memory.screen` | The widgets and their texts | Always |
| `memory.bands` | The lines of the display that are being drawn | Always, unless you give a `framebuffer` or drive a video output |
| `memory.images` | One row of an image while it is drawn | For compressed images, scaled images, and palette images in external storage |
| `memory.storage` | What the library reads ahead from external storage | With a `storage` driver |
| `memory.font_cache` | Characters of fonts in external storage | Optional. It makes that text faster. There is no cache without a buffer, even with `alloc`. |

With the runtime, there is one more. It goes into the structure of `mui_rt_begin()`:

| Buffer | What goes into it | When you need it |
| --- | --- | --- |
| `script` | The variables and the working memory of the scripts | When the bundle has scripts |

## Find the right sizes

**The screen.** Start with a generous buffer, show your largest screen, and read the most that it used:

```c
printf("%u bytes\n", (unsigned)mui_mem_peak());
```

Use that number plus a margin. A margin is necessary because deleted widgets can leave gaps that are too small for new ones. If your program replaces one page
with another, visit all of them first.

**The display lines.** `MUI_BAND_BYTES(width, lines)` gives the bytes. More lines mean fewer transfers. With `double_buffer`, give twice as much, and the
library draws one half while it sends the other. The following table gives sizes to start from, for a display that is 320 pixels wide, in RGB565:

| RAM for drawing | Lines | `double_buffer` | Bytes |
| --- | ---: | --- | ---: |
| Little | 4 | `false` | 2,560 |
| Moderate | 8 | `true` | 10,240 |
| Plenty | 24 | `true` | 30,720 |

**Images and scripts.** The tools print the number. `mui_bake` prints what each image needs, and `mui_screen --conf` prints what the images and the scripts of
a bundle need. Images draw one at a time, so the largest one decides. An image that you scale needs one more row, at its scaled width.

**Storage.** Leave it out to use 512 bytes from `alloc`, or give a buffer of that size.

**The font cache.** Between 1 KB and 4 KB is typical. As an estimate, 2 KB holds about 30 characters of a 14-pixel font.

## When memory runs out

Nothing breaks, and your error handler hears `MUI_ERR_NO_MEMORY`:

- A widget that doesn't fit isn't created. Its function returns `NULL`, and other calls ignore a `NULL` widget.
- A text that doesn't fit leaves the old text in place.
- An image that doesn't fit isn't drawn, and the library tries again the next time that it draws the area.
- A page that doesn't fit isn't loaded, and the runtime gives back what the page took.

Set the `error` member in every product, so that you see this while you develop. To check one screen that you build in C, compare the count of failures:

```c
uint16_t before = mui_mem_failures();
build_settings_screen();
if (mui_mem_failures() != before) show_error();
```

`mui_mem_failures()` counts only the memory for widgets. If the scripts don't get their memory, `mui_rt_begin()` returns false, and the log says how many bytes they
need.

## Stop and start again

`mui_deinit()` deletes every widget, stops the runtime, and gives back all memory. You can then use your buffers for something else, and call `mui_begin()` again
later. Calling `mui_begin()` a second time does the same by itself.

> **Important:** Don't call `mui_deinit()` or `mui_rt_end()` from a `board` function. The script that called the function is still running, and its memory would be gone.
> Set a flag instead, and stop in your main loop.

## What to remember

- Give a buffer, or give `alloc` and `free`. The library has no other memory for screens.
- Measure the screen memory with `mui_mem_peak()`, and add a margin.
- The tools print what images and scripts need.

Next, [Port mUI to your board](13-porting.md) connects the library to your hardware.
