# mUI at a glance

A microcontroller often has less memory than one picture of its own display. mUI draws a user interface anyway, because it never
holds the whole picture. This chapter shows the parts of mUI, and follows one touch from the finger to the display.

> **In this chapter:** You learn the following:
>
> - Which questions mUI answers, and which part answers each one.
> - What runs on your PC, and what runs on the device.
> - What happens between a touch and the new pixels.
> - Which rules shaped the design.

## What mUI does for you

The following table lists the questions that come up in a product with a display, and the part of mUI that answers each one.

| Question | Part | Chapter |
| --- | --- | --- |
| How do I put a button on the display and react to it? | Core | [4](04-core.md) |
| How do I do that without memory for a full picture? | Core | [5](05-rendering.md) |
| How do I make it look right? | Core | [6](06-widgets-and-style.md) |
| How do I change a screen without a new firmware? | Runtime | [7](07-runtime-screens.md) |
| How do I add behavior to a screen without C? | Runtime | [8](08-script-language.md) |
| How do I store many screens, fonts, and images? | Runtime and tools | [9](09-screens-and-bundles.md) |
| How do I draw a screen with the mouse? | Studio | [10](10-two-outputs.md), and [Studio's own guide](https://github.com/TannerHollis/mUI-Studio/blob/main/docs/GUIDE.md) |

## The parts

mUI has three parts, and each one works without the ones that come after it. The following figure shows where they run.

![On the PC, mUI Studio uses the asset tools, and they hand C code or files to the device. On the device, your firmware uses the optional runtime, which uses the core, which drives the display, touch, and flash.](figures/02-parts.svg "What runs on your PC, and what runs on the device")

- **The core** is a C99 library. It keeps a tree of widgets, draws the parts that changed, and turns touches and keys into events.
- **The runtime** is optional. It builds the same widgets from a compiled screen that the device loads, and it runs the screen's scripts.
- **mUI Studio** is a desktop editor. Its canvas draws with the real library, and it exports C code or a bundle.

The tool `mui_bake` sits between them. It converts fonts and images to the form that the core reads.

> **Key idea:** A firmware that doesn't link the runtime pays nothing for it. You start with the core, and add a part only when
> you need what it does.

## From a touch to the display

Your main loop calls three functions, and mUI does its work inside them. The following figure shows one pass.

![Six steps in a row: input, events, changes, layout, draw, and send.](figures/02-loop.svg "One pass of the main loop")

1. **Input.** You report the touch with `mui_input_pointer()`. The library finds the object under the finger.
2. **Events.** The widget reacts, for example by moving its knob, and the library calls your callback.
3. **Changes.** Your callback calls a setter, such as `mui_label_set_text()`. The setter stores the value and marks the object's
   area as changed. It draws nothing.
4. **Layout.** When you call `mui_refresh_step()`, containers first give their children a place.
5. **Draw.** The library draws one band, which is a strip of rows, into a small buffer. It draws only inside the changed areas.
6. **Send.** Your `flush` function starts a transfer and returns. An interrupt reports the end of the transfer later.

Nothing on the screen changed? Then steps 4 to 6 do nothing, and the display gets no data.

## The folders

The following table shows where each part is, and roughly how many lines of C or C++ it has.

| Folder | What it holds | Lines |
| --- | --- | ---: |
| `include/mui` | The C header, the C++ wrapper, and the build options | 2,300 |
| `src` | The core, without the widgets | 4,100 |
| `src/widgets` | One file for each of the 26 widgets | 2,900 |
| `rt` | The runtime, the script compiler and VM, and their tools | 12,600 |
| `tools` | `mui_bake`, the asset converter | 600 |

The [source map](B-source-map.md) describes every file.

## The rules behind the design

The following rules explain most of the choices in the code:

- **No framebuffer needed.** The library draws the screen in bands, so memory depends on the size of a band.
- **The CPU doesn't wait for a transfer** unless it needs the buffer back.
- **One format for each build.** The pixel format is a build option, so the code for the other five isn't in your firmware.
- **Integer math only.** A Cortex-M0 has no floating-point unit.
- **Each feature has a switch.** A feature that you turn off costs no flash and no RAM.
- **One caller.** The library isn't reentrant, so it needs no locks. Only four functions are safe in an interrupt.
- **An error never breaks the screen.** If memory runs out, a constructor returns `NULL` and leaves nothing behind, and a setter
  keeps the old value.

## What mUI isn't

mUI is small, and some things are missing because of that:

- It has no smooth scaling, rotation, or video.
- Text runs from left to right, one character after the other. There is no shaping for scripts such as Arabic, and no bidirectional text.
- It isn't a driver. You write the code that talks to your display and touch controller.
- It has no history in the field. The tests run on a PC, and no physical board has run mUI yet.

[Limits](15-limits.md) has the full list.

## What to remember

- The core draws widgets, the runtime builds widgets from compiled screens, and Studio makes the screens.
- Setters mark areas as changed, and the refresh draws them later.
- Memory depends on the size of a band, not on the size of the display.

Next, [Guided tour](03-guided-tour.md) runs each part on your PC.
