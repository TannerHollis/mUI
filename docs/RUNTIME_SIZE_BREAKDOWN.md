# Size breakdown of the runtime

This page shows what the runtime costs on a Cortex-M0+, and where the bytes are. Each
number comes from a build.

To decide what to leave out, start with
[Choose your features](guide/11-choose-your-features.md), which lists every switch with
what it saves. For whole firmwares with every widget, see
[Presets](RUNTIME_TARGET.md#presets).

- **Compiler:** GCC 13.3.1 (`arm-none-eabi-gcc`), `-mcpu=cortex-m0plus -mthumb -Os
  -ffunction-sections -fdata-sections`, linked with `--gc-sections`, newlib-nano.
- **Firmware:** `tests/arm_rt`, with a bundle of one scripted screen, input, and two
  widgets: a label and a button.

To make the tables again, run one command from the root of the repository. It takes a few
minutes, because it also builds the firmware once for each switch:

```powershell
python rt/tools/size_breakdown.py --gcc-prefix PATH/arm-none-eabi- --out out/size
```

The tool writes `out/size/breakdown.md`. Flash is code, constants, and initialized data.
RAM is initialized data and `bss`: the static RAM that the firmware has before it loads a
screen. It leaves out the memory that you give, which
[The screen's memory](#the-screens-memory) helps you size.

## Totals

| Build | Flash (B) | RAM (B) | Code and constants | Data | Bss |
| --- | --- | --- | --- | --- | --- |
| full | 46,348 | 2,204 | 46,224 | 124 | 2,080 |
| lean | 42,648 | 2,168 | 42,536 | 112 | 2,056 |
| full, no float | 41,205 | 2,204 | 41,081 | 124 | 2,080 |
| lean, no float | 37,317 | 2,168 | 37,205 | 112 | 2,056 |

"Lean" turns off `MUI_USE_ASSETS`, `MUI_USE_STYLES`, `MUI_USE_SHADOW`, and
`MUI_USE_TOUCH_EXTRAS`. No script of this firmware uses `float`, so "no float" shows what
`MUI_USE_FLOAT=0` saves.

The size tests report 4 B more for the same firmware. For more variants, such as
link-time optimization, see
[Leave out what you don't use](RUNTIME_LANGUAGE.md#leave-out-what-you-dont-use).

## By layer

| Layer | Code | Constants | Data | Bss | Flash |
| --- | --- | --- | --- | --- | --- |
| core | 17,856 | 448 | 113 | 877 | 18,417 |
| muis | 11,554 | 351 | 0 | 495 | 11,905 |
| runtime | 8,008 | 288 | 0 | 624 | 8,296 |
| libraries | 5,922 | 136 | 0 | 32 | 6,058 |
| strings | 0 | 1,084 | 0 | 0 | 1,084 |
| firmware | 212 | 329 | 0 | 5 | 541 |

- **core** is the library: the object tree, drawing, the display, images, fonts, and the
  two widgets.
- **runtime** is the loader, the bundle reader, navigation, properties, tags, and timers.
- **muis** runs the scripts: the VM (`mui_sc_vm.c`) and the engine (`mui_rt_sc.c`).
- **libraries** is what the linker takes from the C library and `libgcc`: most of it is
  floating point and integer division in software, which the Cortex-M0+ needs. The
  engine uses no `printf()` or `strtol()`, and nothing calls `malloc()`.
- **strings** is the text of every file: messages, switch names, and names that scripts
  and the bundle use.
- **firmware** is the test's `main.c`, with its bundle.

## By source file

Files under 100 B are left out. The linker merges equal strings of all files, so they
have a row of their own. The last column names the switch that removes the file. Where a
row names several switches, their `MUI_USE_` is left out.

| File | Layer | Code | Constants | Data | Bss | Flash | Can you leave it out? |
| --- | --- | --- | --- | --- | --- | --- | --- |
| mui_sc_vm | muis | 9,004 | 212 | 0 | 0 | 9,216 | `MUI_USE_SCRIPTS`. `FLOAT`, `STRINGS`, `TEMPLATES`, and `ASSETS` remove parts of it |
| mui_obj | core | 5,358 | 384 | 112 | 78 | 5,854 | No. `FLICK`, `GESTURES`, `MULTITOUCH`, and `TOUCH_EXTRAS` remove parts of it |
| mui_rt | runtime | 4,348 | 28 | 0 | 92 | 4,376 | No, it is the loader |
| mui_image | core | 2,950 | 0 | 0 | 163 | 2,950 | Partly, with `IMAGE` and the `IMG_` switches. The code that draws text is here too |
| mui_rt_sc | muis | 2,550 | 139 | 0 | 495 | 2,689 | `MUI_USE_SCRIPTS` |
| mui_draw | core | 2,600 | 0 | 0 | 0 | 2,600 | No |
| mui_2d | core | 1,668 | 0 | 1 | 29 | 1,669 | No |
| mui_display | core | 1,624 | 0 | 0 | 154 | 1,624 | No |
| libgcc.a(subsf3.o) | libraries | 1,224 | 0 | 0 | 0 | 1,224 | `MUI_USE_FLOAT` |
| strings of all files, merged | strings | 0 | 1,084 | 0 | 0 | 1,084 | No, see [Text](#text) |
| libgcc.a(addsf3.o) | libraries | 996 | 0 | 0 | 0 | 996 | `MUI_USE_FLOAT` |
| mui_anim | core | 976 | 0 | 0 | 352 | 976 | `MUI_USE_ANIM` |
| mui_rt_props | runtime | 896 | 0 | 0 | 4 | 896 | `MUI_USE_SCRIPTS` |
| mui_rt_bundle | runtime | 816 | 8 | 0 | 4 | 824 | `MUI_USE_PAGES` |
| mui_rt_nav | runtime | 756 | 0 | 0 | 170 | 756 | `MUI_USE_PAGES` |
| mui_asset | core | 748 | 0 | 0 | 43 | 748 | No, it reads fonts and images |
| libgcc.a(mulsf3.o) | libraries | 692 | 0 | 0 | 0 | 692 | `MUI_USE_FLOAT` |
| libgcc.a(divsf3.o) | libraries | 556 | 124 | 0 | 0 | 680 | `MUI_USE_FLOAT` |
| mui_mem | core | 592 | 0 | 0 | 24 | 592 | No, it is the free list of the screen's buffer |
| label | core | 534 | 32 | 0 | 0 | 566 | `MUI_USE_LABEL` |
| main | firmware | 212 | 329 | 0 | 5 | 541 | It is the test itself, with its bundle of 329 B |
| button | core | 470 | 32 | 0 | 0 | 502 | `MUI_USE_BUTTON` |
| libgcc.a(_divsi3.o) | libraries | 468 | 0 | 0 | 0 | 468 | No |
| mui_rt_script | runtime | 416 | 0 | 0 | 294 | 416 | Partly: `TIMERS` removes the timers, and `SCRIPTS` the engine hook |
| mui_rt_tags | runtime | 296 | 80 | 0 | 0 | 376 | Partly: each tag goes with its widget |
| mui_sys | core | 336 | 0 | 0 | 34 | 336 | No |
| libgcc.a(_udivsi3.o) | libraries | 276 | 0 | 0 | 0 | 276 | No |
| mui_rt_begin | runtime | 260 | 0 | 0 | 48 | 260 | `MUI_USE_PAGES` |
| mui_rt_assets | runtime | 188 | 0 | 0 | 12 | 188 | `MUI_USE_ASSETS` |
| libgcc.a(floatsisf.o) | libraries | 160 | 0 | 0 | 0 | 160 | `MUI_USE_FLOAT` |
| libgcc.a(gesf2.o) | libraries | 144 | 0 | 0 | 0 | 144 | `MUI_USE_FLOAT` |
| libgcc.a(lesf2.o) | libraries | 144 | 0 | 0 | 0 | 144 | `MUI_USE_FLOAT` |
| libgcc.a(floatunsisf.o) | libraries | 140 | 0 | 0 | 0 | 140 | `MUI_USE_FLOAT` |
| crt0 | libraries | 128 | 8 | 0 | 0 | 136 | No |
| libgcc.a(_arm_cmpsf2.o) | libraries | 116 | 0 | 0 | 0 | 116 | `MUI_USE_FLOAT` |
| mui_rt_tag_list | runtime | 0 | 116 | 0 | 0 | 116 | Partly: each tag goes with its widget |

## The largest symbols

| Symbol | Bytes | Kind |
| --- | --- | --- |
| run.constprop.0 | 5,720 | code |
| screen_read | 1,404 | code |
| __aeabi_fsub | 1,224 | code |
| mui_input_pointer | 1,040 | code |
| __aeabi_fadd | 994 | code |
| mui_sc_init | 824 | code |
| draw_shape.constprop.0 | 788 | code |
| draw_shadow | 708 | code |
| __aeabi_fmul | 692 | code |
| sys | 636 | code |
| mui_sc_event | 612 | code |
| __aeabi_fdiv | 556 | code |
| mui_refresh_step | 540 | code |
| mui_rt_sc_start | 520 | code |
| mui_2d_copy | 512 | code |
| mui_draw_text_box | 484 | code |
| draw | 464 | code |
| __divsi3 | 460 | code |
| g_vm | 456 | bss |
| mui_2d_fill | 432 | code |

`run` is the loop of the VM that runs each instruction, and `screen_read` is the loader.
The names that start with `__aeabi_f` are floating point. The compiler adds `.constprop`
to a function that it specialized.

## Text

A few functions only return text for the log. No switch removes them. This is what the
firmware would save without them:

| Text | Flash saved |
| --- | --- |
| The status texts of the VM (`mui_sc_status_text()`) | 328 |
| The error texts of the loader (`mui_rt_error_text()`) | 208 |
| The names of the switches in a load error (`mui_rt_need_name()`) | 196 |
| The log text of the runtime and the engine (`mui_rt_log_about()`) | 80 |
| All four together | 828 |

## RAM

### Static RAM

| Symbol | Bytes | What it is |
| --- | --- | --- |
| g_vm | 456 | The state of the script engine |
| g_pool | 352 | The animations: `MUI_MAX_ANIMS` |
| g_timer | 288 | The timers: `MUI_MAX_TIMERS` |
| d | 148 | The display, with `MUI_MAX_DIRTY` rectangles |
| g_hdr | 136 | The font cache's headers: `MUI_MAX_CACHED_FONTS` |
| g_stack | 96 | The pages to go back to: `MUI_MAX_BACK` |
| g_style | 64 | The style of the display |
| opened.0 | 48 | The bundle that `mui_rt_begin()` opened |
| g_screen | 48 | The root element |
| Everything else | 568 | Initialized data, pointers, counters, and small buffers |

There are no queues: events run at once.

### Every user of RAM

Each user is static, on the stack while a load runs, or in memory that you give. Only the
page changes while the program runs. The bytes are for `tests/arm_rt`.

| User | Bytes | Where |
| --- | --- | --- |
| The state of the library, the runtime, and the scripts | 2,204 | Static |
| The loader | about 550 | The stack, during a load |
| The page: its document, elements, ids, handlers, and texts | 284 | `memory.screen` |
| The lines of the display: 128 pixels &times; 2 bytes &times; 8 lines | 2,048 | `memory.bands` |
| The variables and the stack of the scripts | 8 | `script` |
| A row or two of a compressed or scaled image, and 4 bytes for each color of a palette in storage | None in this firmware | `memory.images` |
| What is read ahead from external storage | None in this firmware | `memory.storage` |

### Per element, per screen, and per timer

These are the sizes of the structures on a Cortex-M0+. Timers and animations are in
static tables. The rest is in the screen's memory.

| Structure | Bytes |
| --- | --- |
| An element (`struct mui_obj`) | 48 |
| `label` | 72 |
| `panel` | 56 |
| `checkbox` | 68 |
| `image` | 64 |
| `textfield` | 64 |
| `listbox` | 80 |
| `textarea` | 92 |
| `chart` | 76 |
| `flex` row or column | 56 |
| `grid` | 60 |
| A loaded screen (`struct mui_rt_doc`) | 28 |
| An element with an `id`, on top of the element | 12 |
| An element with handlers, on top of the element | 20 |
| A style record (`bg`, `color`, ...) | 68 |
| A timer | 36 |
| An animation slot | 44 |
| The VM (`struct mui_sc_vm`) | 456 |

For example, a `label` with an `id` and an `onclick` costs 72 + 12 + 20 = 104 B, and its
text.

### The screen's memory

Every block in `memory.screen` costs its size rounded up to 4 bytes, and 4 bytes
of header: `block(n)` = 4 + `n` rounded up to 4. On a 64-bit host it is 8 + `n`
rounded up to 8. The buffer holds the page only, so size it for the largest one. If
the bands and the storage buffer come from the same heap, add them:

- **The bands:** `block(stride × band_lines)`, where `stride` is the bytes of
  one line (`MUI_STRIDE(width)`). Twice that with `double_buffer`. None with a
  `framebuffer`.
- **The storage buffer:** `block(512)`, if you set `storage`.
- **The page:** `block(28)` for the document and `block(48)` for its root. Then,
  for each element, including those that its templates and scripts add at run
  time:

| Part | Cost |
| --- | --- |
| The element | `block(widget)`, with the widget from the next table |
| Its text, in a `label`, `button`, or tab title | `block(len + 1)` |
| An `id` | `block(12 + len)` |
| Handlers | `block(20 + n)`, where `n` is the bytes of the three names, each with its zero |
| A style of its own, from attributes, a class, or a `<style>` rule | `block(68)` |
| Text that the tag keeps (`checkbox`, `radio`, `tooltip`) | `block(4 + len + 1)` |
| A `grid`'s tracks | `block(4 + 2 × tracks)` |
| List rows (`listbox`, `combobox`, `roller`) | `block(4 + 4 × rows + bytes of the rows)` |
| A `chart` | `block(2 × points × series)` |
| A `textfield` or `textarea` | `block(capacity)` |
| A `dialog` | A `label` each for the title and the message, and a `button` for each choice, each with its text |
| A `tabview` | A `panel` for each tab |
| A `combobox` that is open | A `listbox` and its rows, and `block(8)` |

| Widget | Bytes | Widget | Bytes | Widget | Bytes |
| --- | --- | --- | --- | --- | --- |
| element (`separator`, `mui`) | 48 | `arc` | 60 | `button` | 56 |
| `chart` | 76 | `checkbox` | 68 | `combobox` | 64 |
| `dialog` | 52 | `row`, `column` | 56 | `grid` | 60 |
| `image` | 64 | `keyboard` | 52 | `label` | 72 |
| `listbox` | 80 | `panel`, `tab` | 56 | `progress` | 52 |
| `radio` | 60 | `roller` | 72 | `scrollbar` | 64 |
| `scrollview` | 76 | `slider` | 56 | `spinner` | 52 |
| `tabview` | 100 | `textarea` | 92 | `textfield` | 64 |
| `toggle` | 52 | `tooltip` | 60 | | |

Pages swap one at a time, so the largest page counts, not the sum. For example,
the page of `tests/arm_rt` is a document and its root (32 + 52), a `label` with an
`id` and its text "Hi" (76 + 20 + 8), and a `button` with its text and one
handler (60 + 8 + 28): 284 B. The build report of Studio gives this size for a project. To
check it on the board, load your largest page and read `mui_mem_peak()`.

### Memory from buffers or an allocator

For each purpose, you give a buffer or your allocator: see
[Memory](guide/12-memory.md). The choice costs almost nothing in flash. This is
`tests/arm_rt` built both ways:

| Memory | Flash (B) | Static RAM (B) | Test |
| --- | --- | --- | --- |
| Buffers | 46,352 | 2,204 | `size_muis_m0` |
| An allocator, with one buffer of 8 KB as its heap | 46,392 | 2,208 | `size_muis_heap_m0` |

The 40 B are the test's own allocator, which is as small as one can be. A real heap adds
its own code.

## What could still get smaller

None of these is a switch today:

| Idea | Flash saved | What you give up |
| --- | --- | --- |
| A switch for the texts of errors and the log | 0.8 kB, measured in [Text](#text) | Readable errors |
| Skip the checks of a script image that you trust | 0.3 to 0.5 kB, estimated | A damaged image can run |
| Merge the load and store instructions of the VM | 0.3 to 0.6 kB, estimated | Nothing, but compiled scripts change |
