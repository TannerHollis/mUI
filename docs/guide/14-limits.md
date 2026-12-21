# Limits

Every design gives something up. This chapter lists what mUI can't do, what it assumes, and what nobody has checked yet, so you can decide whether it fits your
product.

> **In this chapter:** You learn the following:
>
> - What to know before anything else.
> - What each part can't do.
> - What has been tested, and what hasn't.
> - What to check on your own hardware.

## Read this first

The following table lists the limits that matter most.

| Limit | What it means for you |
| --- | --- |
| mUI has never run on a physical board. | The tests run on a PC. For the Cortex-M0 and the Cortex-M0+, the code is compiled and its size is measured, but it isn't run. |
| No speed was measured on a microcontroller. | This guide has no frames per second. Measure on your board before you promise a smooth screen. |
| There is no driver for VGA, DVI, or RGB panels. | The library draws the lines that your video code asks for. A small chip can be too slow for a full page. |
| Text has no shaping. | Languages that join letters or run from right to left don't display correctly. |
| One display, and one caller. | A product with two displays can't use two instances. |
| Not every system has been tried. | Everything builds and passes its tests on Windows and Linux. Studio's window opens on Linux under WSL, but nobody has worked in it there or tried a native Linux desktop. Nobody has built anything on macOS. [Build, test, and extend](13-build-test-extend.md) lists what was tested. |

## What the core can't do

The core leaves out the following:

- **Text.** There is no shaping, no bidirectional text, and no hyphenation. A character is one glyph from a baked font, so a size that you didn't bake isn't available.
- **Images.** There is no rotation and no smooth scaling. An image grows only by whole numbers, or as a nine-slice frame. The library reads its own format, so a device can't open a PNG
  or JPEG file.
- **Drawing.** Gradients are vertical. Shadows stay inside the parent of the object. Alpha and palette images are drawn in software, even with an accelerator.
- **Scrolling.** A list or a scroll view redraws its whole area for each step, so a large one is slow on a slow bus.
- **1-bit displays.** There are no soft edges. The value and the track of an arc are both black, so the user can't tell them apart.
- **16 grays.** The dark mUI preset draws a panel in the gray of the background.

The following limits have a default that you can change in `mui_config.h`:

| Limit | Default | Define |
| --- | ---: | --- |
| Changed areas that are tracked apart | 4 | `MUI_CFG_DIRTY_MAX` |
| Rows or columns of a grid | 8 | `MUI_CFG_GRID_MAX` |
| Animations at once | 8 | `MUI_CFG_ANIM_MAX` |
| Series in a chart | 3 | `MUI_CFG_CHART_SERIES_MAX` |
| Tabs in a tab view | 6 | `MUI_CFG_TABS_MAX` |
| Character ranges in a font | 4 | `MUI_CFG_FONT_RANGES_MAX` |

Coordinates are 16-bit numbers, so a position or a size can't go past 32,767.

## What the runtime can't do

The runtime has these limits:

- A device loads only compiled screens. The compiler on your computer reads a small markup language, without document type definitions and namespaces. Its buffers have fixed sizes.
- Screens can use the tags in the [tag reference](../RUNTIME_TAGS.md). Widgets such as the chart, the list box, and the combo box have no tag, so you create them in C, or write a tag of your own.
- Scripts run in the main context. A long script delays the next refresh.
- Scripts are in `muis` only. A script of another type stops a build or an export.

The script language is newer than the rest. Its design page still lists [open questions](../SCRIPT_LANGUAGE_DESIGN.md#open-questions), so details can change.

## What Studio and its exports can't do

Studio has these limits:

- For a display other than RGB565 or 32-bit, the canvas can differ from the device by a small step in blended pixels, because it draws in 32-bit color and then reduces the colors. See
  [Canvas and device differences](https://github.com/TannerHollis/mUI-Studio/blob/main/EXPORT.md#canvas-and-device-differences).
- The C export can't do everything that the runtime can, because it has no screen loader on the device. See
  [Export a project as C code](https://github.com/TannerHollis/mUI-Studio/blob/main/EXPORT.md).
- A test of board events doesn't run timers, and it doesn't change the screen.

## What has been checked

The following table says how each claim about quality was tested.

| Claim | How it was checked |
| --- | --- |
| Widgets behave the same in all six formats | Behavior tests for each format |
| Drawing didn't change by accident | A checksum of a reference scene for each format |
| Running out of memory leaves nothing behind | A test that makes each allocation of a screen with every widget fail in turn |
| Damaged compiled screens don't crash the runtime | Fuzzers that change compiled screens and scripts at random |
| A widget can be left out | One build for each of the 26 widgets |
| Lines on request match the normal renderer | A test that compares the pixels for each format, slice size, and direction |
| Exported C draws what the runtime draws | Tests in Studio that compare the pixels |
| The sizes | Tests that compile for the Cortex-M0 and the Cortex-M0+ |

The following things haven't been checked:

- Any display controller, touch controller, or flash chip, with a real driver.
- Real interrupts. The simulator and the tests imitate them.
- Any accelerator, such as DMA2D, and any chip with a data cache.
- The time that drawing takes on a microcontroller. The cycle counts for video output come from a simulator.
- Video output with real hardware, or on two real microcontroller cores. The tests use two threads on a PC.
- Long operation, such as days with many created and deleted objects in a small heap.

## Before you ship

Check the following on your own hardware:

1. Run every screen with the memory that the product has, and log `MUI_ERR_NO_MEMORY`.
2. Pull the display connector, and confirm that your main loop keeps running.
3. Measure the time of `mui_refresh()` for the largest change on each screen.
4. Leave the product running overnight while something changes on the screen, and compare the free memory before and after.
5. Call `mui_asset_verify()` for each asset after a firmware update.

## What to remember

- The core is tested on a PC and compiled for small Arm chips. Your board may be the first that runs it.
- Text is left to right, and images don't rotate or scale smoothly.
- Measure the speed yourself.

Next, the [Script reference](A-script-reference.md) starts the appendixes.
