# About this guide

mUI is a user interface library for microcontrollers, with an optional runtime that loads screens on the device and
a desktop editor, mUI Studio. This guide explains how all of it works, from the idea to the source files.

> **In this chapter:** You learn the following:
>
> - Who the guide is for, and what it assumes.
> - Which chapters to read for what you want to do.
> - How to run the examples next to the text.

## Who this guide is for

The guide is for a firmware developer who wants to understand mUI well enough to use it in a product, to find out why a
screen looks or behaves as it does, and to change the library.

You need to read C, and to know what an interrupt and a DMA transfer are. You don't need experience with graphics. If you
only draw screens in Studio, you can skip the C code and still follow chapters 3, 7, and 8.

## How the guide is organized

The chapters build on each other, and the following table shows what each part covers.

| Part | Chapters | What you get from it |
| --- | --- | --- |
| I: Get oriented | 1 to 3 | What mUI consists of, and a tour of it on your PC |
| II: The core | 4 to 6 | Objects and events, how pixels reach the display, and widgets with their styles |
| III: The runtime | 7 to 9 | Compiled screens, the script language, and the files that a device loads |
| IV: The tools | 10 | The two outputs of a Studio project |
| V: Your product | 11 to 15 | What to include, memory, porting, building and extending, and what mUI can't do |
| Appendixes | A to C | Script reference, source files, and terms |

### Reading paths

If you have limited time, choose one of the following paths:

- **The whole idea in one sitting.** Read chapters [2](02-mui-at-a-glance.md), [3](03-guided-tour.md), and
  [10](10-two-outputs.md).
- **Write screens in C.** Read chapters [4](04-core.md), [5](05-rendering.md), and [6](06-widgets-and-style.md), and then
  [11](11-choose-your-features.md), [12](12-memory.md), and [13](13-porting.md).
- **Draw screens in Studio.** Read chapters [3](03-guided-tour.md), [7](07-runtime-screens.md), and
  [8](08-script-language.md), and then the [Studio user guide](https://github.com/TannerHollis/mUI-Studio/blob/main/docs/GUIDE.md).
- **Change the library.** Read chapters [4](04-core.md), [5](05-rendering.md), and [14](14-build-test-extend.md), and keep
  the [source map](B-source-map.md) at hand.

Whichever path you take, read [Limits](15-limits.md) before you put mUI in a product.

### Guide and reference

The guide explains ideas and shows examples. It doesn't repeat the full tables. The following table shows where those are.

| For | Read |
| --- | --- |
| Every function and its rules | The comments in `include/mui/mui.h` |
| Every widget and feature, its switch, and its size | [Choose your features](11-choose-your-features.md) |
| Every other build option and its default | `include/mui/mui_config.h` |
| Each step of a port, and each feature in C | [Porting guide](../PORTING.md) |
| Every tag and attribute | [Tags and attributes](../RUNTIME_TAGS.md) |
| Every script function | [Script language reference](../RUNTIME_LANGUAGE.md) |
| Every panel and command of the editor | [Studio user guide](https://github.com/TannerHollis/mUI-Studio/blob/main/docs/GUIDE.md) |

## Conventions

The guide uses the following styles:

| Style | Meaning | Example |
| --- | --- | --- |
| **Bold** | Text in the user interface | Click **Build Resources**. |
| `Code` | Names of functions, files, tags, and options | `mui_refresh()`, `main.c`, `<slider>` |
| *Italic* | A term where it's defined | A *band* is a strip of rows. |

Names that start with `mui_` or `MUI_` belong to the library. Names that start with `muis_` belong to scripts that mUI Studio
exported as C.

Quoted notices mark text with a special role. The following ones appear most:

> **Key idea:** One thought that the rest of a chapter depends on.

> **Try it:** Something to do while you read.

> **Limitation:** Something that mUI doesn't do, or does only in part.

## The sample screen

Several chapters use the same small screen, so the numbers become familiar. It is a thermostat with a label, a slider for the
set point, and a label that shows the value. The following picture shows it at twice its size of 240 by 135 pixels.

![The word Temperature, a slider in the middle of its range, and the number 23.](images/03-thermostat.png "The sample screen")

Studio comes with a larger thermostat as a sample project, `mUI-Studio/examples/thermostat.muiproj`. The [guided
tour](03-guided-tour.md) uses both.

## Run the examples

The C examples are in [`docs/guide/examples`](examples/ch03_thermostat.c), and they run on your PC. The build compiles each one and
runs it as a test, so the code in the text is code that works. To build and run everything, see
[Build the library](14-build-test-extend.md#build-the-library).

## Licenses

What you put into your firmware, you can keep closed:

| Part | License |
| --- | --- |
| The library, the runtime, their tools, the examples, and this guide | [Apache License 2.0](../../LICENSE) |
| The code that the tools and Studio write into your project | Apache License 2.0 |
| A baked font or image | The license of the file that it came from |
| mUI Studio, the program | GPL-3.0 |

If you ship the library, include a copy of its license and its [`NOTICE`](../../NOTICE) file. The [README](../../README.md#license) lists the
fonts and the third-party code, which keep their own licenses.

## What to remember

- The guide explains, and the reference pages list.
- The core is chapters 4 to 6, and it is all that a product needs. The runtime and Studio are optional.
- mUI has never run on a physical board. The guide says so wherever it matters.

Next, [mUI at a glance](02-mui-at-a-glance.md) shows the parts of mUI and how a touch becomes pixels.
