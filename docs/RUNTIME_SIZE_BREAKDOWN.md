# Size breakdown of the runtime

This page measures what the runtime costs on a Cortex-M0+, so that you can decide
what to remove. Nothing here is estimated: each number comes from a build.

- Date: 2026-12-18
- Commit: static memory (the loader allocates nothing, and the library takes its
  memory from one pool), on top of `a806a46`
- Compiler: GCC 13.3.1 (`arm-none-eabi-gcc`), `-mcpu=cortex-m0plus -mthumb -Os
  -ffunction-sections -fdata-sections`, linked with `--gc-sections`, newlib-nano
- Firmware: `tests/arm_sc/main.c` for the totals, layers, files, and symbols (a
  scripted screen from a bundle, two tags: `label` and `button`, 1 KB of script
  memory, and a pool of 4 KB), and `tests/arm_all/main.c` for the switches (every
  tag registered, and a pool of 8 KB)
- Memory: the tables are from builds before the memory profiles, with one pool
  for everything; see [Memory profiles](#memory-profiles) for each profile now.
  No firmware links `malloc()` or `free()` but the one that measures it

The board loads format 2 of the compiled screen: operations that the compiler
resolved on your computer. For what that saved at each step, see
[the loader study](LOADER_STUDY.md#status).

To reproduce all the tables, run one command from the root of the repository. It takes
about 3 minutes:

```powershell
python rt/tools/size_breakdown.py --gcc-prefix PATH/arm-none-eabi- --out out/size
```

The tool writes `out/size/breakdown.md`, which holds the same tables without the
tags. Flash is code, constants, and initialized data. RAM is initialized data and
`bss`: the static RAM that the firmware has before it loads a screen. It leaves
out the features' static blocks and the firmware's heap, which you size: see
[The screen's memory](#the-screens-memory).

Each line has a tag:

- **N**: needed in any build.
- **S**: optional with a switch that exists today.
- **C**: could be made optional. The line says how, and the effort.

## Totals

| Build | Flash (B) | RAM (B) | Code and constants | Data | Bss |
| --- | --- | --- | --- | --- | --- |
| full | 42,220 | 3,248 | 42,096 | 124 | 3,124 |
| lean | 40,644 | 3,224 | 40,520 | 124 | 3,100 |
| full, no float | 37,080 | 3,248 | 36,956 | 124 | 3,124 |
| lean, no float | 35,316 | 3,224 | 35,192 | 124 | 3,100 |

"Lean" turns off `MUI_SC_ASSETS`, `MUI_RT_PROPS_EXTRA`, `MUI_RT_WATCH`,
`MUI_RT_THEME`, `MUI_CFG_PANEL_NONE`, `MUI_CFG_TOUCH_THROUGH`, `MUI_CFG_CLICK_UP`,
and `MUI_CFG_SLIDE_OFF`. The test firmware has no `float` in its script, so
"no float" shows what `MUI_SC_FLOAT=0` saves: 5,160 B.

## By layer

| Layer | Code | Constants | Data | Bss | Flash |
| --- | --- | --- | --- | --- | --- |
| core | 14,948 | 480 | 113 | 934 | 15,541 |
| muis | 11,260 | 347 | 0 | 491 | 11,607 |
| runtime | 7,288 | 160 | 0 | 561 | 7,448 |
| libraries | 5,810 | 136 | 0 | 32 | 5,946 |
| strings | 0 | 1,136 | 0 | 0 | 1,136 |
| firmware | 164 | 337 | 0 | 1,072 | 501 |

- **core** is the library: the object tree, drawing, 2D, the display, images, fonts,
  and the widgets that the two registered tags use.
- **runtime** is the loader: `mui_rt.c`, the bundle reader, assets, navigation,
  properties, tags, and timers.
- **muis** is the interpreter: the VM (`mui_sc_vm.c`) and the engine (`mui_rt_sc.c`).
- **libraries** is what the linker takes from the C library and `libgcc`: soft float
  (`__aeabi_fadd`, `fsub`, `fmul`, `fdiv`, and the compare and convert routines, about
  5.2 kB with the VM's own float code), integer divide (`__divsi3`, `__udivsi3`: the
  Cortex-M0+ has no divide instruction), `memcpy`,
  `memmove`, `memset`, `memcmp`, `memchr`, `strcmp`, `strncmp`, `strlen`, `strchr`, and
  `strcpy`. The engine uses no `printf()` or `strtol()`.
- **strings** is the text of every file, merged by the linker: error and log
  texts, switch names, and the names that scripts and the bundle use.
- **firmware** is the test's `main.c`: its 325-byte bundle, the display, and the
  script memory.

## By source file

Files under 100 B are left out. The constants of a file don't include its strings, which have a row of their own: the linker merges equal strings of all files, so no file's share is known.

| File | Layer | Code | Constants | Data | Bss | Flash | Tag |
| --- | --- | --- | --- | --- | --- | --- | --- |
| mui_sc_vm | muis | 9,024 | 212 | 0 | 0 | 9,236 | N for the interpreter. S: `MUI_SC_FLOAT`, `MUI_SC_STRINGS`, `MUI_SC_TEMPLATES`, `MUI_SC_ATTACH`, `MUI_SC_LISTS`, `MUI_SC_ARRAYS`, `MUI_SC_ASSETS` remove 9.0 kB of it in sum. C: shorten `run()` (see [Ideas](#ideas-that-need-work)) |
| mui_rt | runtime | 3,840 | 24 | 0 | 61 | 3,864 | N for the loader. S: `MUI_RT_STYLE_ATTRS`, `MUI_RT_PERCENT`, `MUI_RT_THEME`, `MUI_RT_IDS`, `MUI_RT_HANDLERS` |
| mui_obj | core | 2,888 | 384 | 112 | 34 | 3,384 | N. S: `MUI_CFG_KINETIC`, `MUI_CFG_MULTITOUCH`, `MUI_CFG_CLICK_UP` |
| mui_image | core | 2,956 | 0 | 0 | 311 | 2,956 | S: `MUI_USE_IMAGE`, `MUI_CFG_IMG_*`. N for text drawing: glyph and font code is in this file |
| mui_draw | core | 2,600 | 0 | 0 | 0 | 2,600 | N |
| mui_2d | core | 2,392 | 0 | 1 | 29 | 2,393 | N |
| mui_rt_sc | muis | 2,236 | 135 | 0 | 491 | 2,371 | N for the engine. S: `MUI_RT_TIMERS`, `MUI_SC_ATTACH`, `MUI_SC_LISTS`, `MUI_SC_TEMPLATES` |
| mui_display | core | 1,796 | 0 | 0 | 138 | 1,796 | N |
| libgcc.a(subsf3.o) | libraries | 1,224 | 0 | 0 | 0 | 1,224 | S: `MUI_SC_FLOAT` |
| strings of all files, merged | strings | 0 | 1,136 | 0 | 0 | 1,136 | N: the linker merges the strings of every file into one block, so no file's share is known. C: shorter texts (see [Text](#text)) |
| libgcc.a(addsf3.o) | libraries | 996 | 0 | 0 | 0 | 996 | S: `MUI_SC_FLOAT` |
| mui_rt_props | runtime | 896 | 0 | 0 | 4 | 896 | N for scripts. S: `MUI_RT_PROPS_EXTRA` (196 B) |
| mui_rt_bundle | runtime | 836 | 0 | 0 | 4 | 836 | S: `MUI_RT_PAGES` |
| libgcc.a(mulsf3.o) | libraries | 692 | 0 | 0 | 0 | 692 | S: `MUI_SC_FLOAT` |
| mui_rt_nav | runtime | 688 | 0 | 0 | 170 | 688 | S: `MUI_RT_PAGES` |
| libgcc.a(divsf3.o) | libraries | 556 | 124 | 0 | 0 | 680 | S: `MUI_SC_FLOAT` |
| mui_asset | core | 584 | 0 | 0 | 42 | 584 | N for fonts and images from storage |
| label | core | 530 | 32 | 0 | 0 | 562 | S: `MUI_USE_LABEL` |
| main | firmware | 164 | 337 | 0 | 1,072 | 501 | The firmware: its bundle (389 B), 1 KB of script memory, and the display |
| button | core | 466 | 32 | 0 | 0 | 498 | S: `MUI_USE_BUTTON` |
| libgcc.a(_divsi3.o) | libraries | 468 | 0 | 0 | 0 | 468 | N: integer divide for a CPU without a divide instruction |
| mui_anim | core | 436 | 0 | 0 | 352 | 436 | S: `MUI_CFG_ANIM` |
| mui_rt_tags | runtime | 296 | 80 | 0 | 0 | 376 | N for the tags that you register. S: `MUI_USE_*` |
| mui_rt_script | runtime | 296 | 0 | 0 | 294 | 296 | S: `MUI_RT_TIMERS`, `MUI_RT_SCRIPTS` |
| libgcc.a(_udivsi3.o) | libraries | 276 | 0 | 0 | 0 | 276 | N: as above |
| mui_rt_mem | runtime | 216 | 0 | 0 | 16 | 216 | N: the code of the modes that the `MUI_RT_MEM_*` macros choose |
| mui_sys | core | 214 | 0 | 0 | 28 | 214 | N |
| mui_rt_assets | runtime | 188 | 0 | 0 | 12 | 188 | S: `MUI_SC_ASSETS` |
| libgcc.a(floatsisf.o) | libraries | 160 | 0 | 0 | 0 | 160 | N: a library routine that the code above needs |
| libgcc.a(gesf2.o) | libraries | 144 | 0 | 0 | 0 | 144 | N: a library routine that the code above needs |
| libgcc.a(lesf2.o) | libraries | 144 | 0 | 0 | 0 | 144 | N: a library routine that the code above needs |
| libgcc.a(floatunsisf.o) | libraries | 140 | 0 | 0 | 0 | 140 | N: a library routine that the code above needs |
| crt0 | libraries | 128 | 8 | 0 | 0 | 136 | N: a library routine that the code above needs |
| panel | core | 86 | 32 | 0 | 0 | 118 | S: `MUI_USE_PANEL` |
| libgcc.a(_arm_cmpsf2.o) | libraries | 116 | 0 | 0 | 0 | 116 | N: a library routine that the code above needs |

## Top 40 symbols

| Symbol | Bytes | Kind | Tag |
| --- | --- | --- | --- |
| run.constprop.0 | 5,720 | code | N. C: see Ideas |
| screen_read | 1,392 | code | N: the loader, with the code of each operation inlined. S: the operations of the switches above |
| __aeabi_fsub | 1,224 | code | S: `MUI_SC_FLOAT` |
| memory | 1,024 | bss | Set by the firmware: the script memory |
| __aeabi_fadd | 994 | code | S: `MUI_SC_FLOAT` |
| mui_sc_init | 824 | code | N. C: a trusted-image build skips checks (about 300 to 500 B) |
| draw_shape.constprop.0 | 788 | code | N |
| draw_shadow | 708 | code | N |
| __aeabi_fmul | 692 | code | S: `MUI_SC_FLOAT` |
| sys | 636 | code | S: `MUI_SC_*` groups |
| mui_sc_event | 612 | code | N for scripts |
| mui_invalidate | 580 | code | N |
| __aeabi_fdiv | 556 | code | S: `MUI_SC_FLOAT` |
| mui_refresh_step | 548 | code | N |
| mui_2d_copy | 512 | code | N |
| mui_draw_text_box | 484 | code | N |
| mui_rt_sc_start | 464 | code | N |
| draw | 464 | code | N |
| __divsi3 | 460 | code | N |
| g_vm | 456 | bss | N for scripts |
| mui_2d_fill | 432 | code | N |
| mui_draw_box | 376 | code | N |
| mui_rt_add | 352 | code | N |
| g_pool | 352 | bss | S: `MUI_CFG_ANIM_MAX` |
| draw_to | 332 | code | N |
| blit | 330 | code | N |
| app | 325 | const | The firmware's bundle |
| mui_2d_blend_mask | 320 | code | N |
| glyph_read | 320 | code | N |
| font_info | 304 | code | N |
| mui_rt_on | 292 | code | N |
| g_timer | 288 | bss | S: `MUI_RT_TIMERS`, `MUI_RT_TIMER_MAX` |
| mui_rt_prop_get | 284 | code | N |
| mui_sc_enter | 280 | code | N |
| mui_2d_blit_indexed | 272 | code | N |
| __udivsi3 | 266 | code | N |
| mui_init | 260 | code | N |
| mui_2d_blend_argb | 260 | code | S: `MUI_CFG_IMG_ARGB` |
| mui_rt_prop_animate | 256 | code | S: `MUI_CFG_ANIM` |
| id_of | 256 | code | N for scripts |

## Switches, one at a time

The firmware is `tests/arm_all` (every tag registered, with the engine; 72,100 B of flash, 3,292 B of RAM). Flash and RAM are what turning the switch off saves. "Also off" lists the switches that need it.

| Switch | Flash saved | RAM saved | Also off | Note | What you give up |
| --- | --- | --- | --- | --- | --- |
| `MUI_SC_FLOAT` | 5,140 | 0 |  |  | The `float` type. |
| `MUI_RT_PAGES` | 3,756 | 188 |  | without the engine | Named pages, `goto`, `back`, and loading screens from a bundle. The engine needs it. |
| `MUI_USE_IMAGE` | 3,356 | 164 | MUI_CFG_IMG_NINE, MUI_CFG_IMG_RLE, MUI_CFG_IMG_SCALE |  | The `<image>` tag and image drawing. |
| `MUI_USE_TEXTAREA` | 2,872 | 16 |  |  | The widget or option of the name. |
| `MUI_USE_LISTBOX` | 2,348 | 0 | MUI_USE_COMBOBOX |  | The widget or option of the name. |
| `MUI_USE_LABEL` | 2,216 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_OBJ_STYLE` | 1,876 | 4 | MUI_CFG_BORDER, MUI_CFG_SHADOW, MUI_RT_STYLE_ATTRS |  | Per-element style: `bg`, `color`, borders, shadows, and themes. |
| `MUI_USE_CHART` | 1,680 | 0 |  |  | The widget or option of the name. |
| `MUI_SC_STRINGS` | 1,680 | 0 |  |  | `print`, `format`, and the string functions. |
| `MUI_USE_SCROLLBAR` | 1,648 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_KEYBOARD` | 1,616 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_BUTTON` | 1,520 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_FLEX` | 1,424 | 0 | MUI_CFG_FLEX_WRAP |  | The widget or option of the name. |
| `MUI_USE_PANEL` | 1,380 | 8 | MUI_CFG_PANEL_NONE |  | The widget or option of the name. |
| `MUI_USE_ROLLER` | 1,372 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_KINETIC` | 1,300 | 0 |  |  | Flick scrolling. |
| `MUI_CFG_SHADOW` | 1,296 | 0 |  |  | `shadow`. |
| `MUI_USE_ARC` | 1,240 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_IMG_SCALE` | 1,180 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_IMG_NINE` | 1,176 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_TABVIEW` | 1,104 | 8 |  |  | The widget or option of the name. |
| `MUI_USE_GRID` | 1,084 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_SCROLLVIEW` | 952 | 0 |  |  | The widget or option of the name. |
| `MUI_SC_TEMPLATES` | 952 | 12 |  |  | `template()` and its copies. |
| `MUI_CFG_IMG_RLE` | 936 | 164 |  |  | The widget or option of the name. |
| `MUI_CFG_ANIM` | 920 | 352 | MUI_CFG_EASING_EXTRA, MUI_CFG_STATE_ANIM |  | `animate()` and fades. |
| `MUI_USE_CHECKBOX` | 916 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_DIALOG` | 880 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_TEXTFIELD` | 876 | 16 |  |  | The widget or option of the name. |
| `MUI_USE_COMBOBOX` | 876 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_SLIDER` | 760 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_RADIO` | 728 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_OPACITY` | 604 | 4 |  |  | `opacity`. |
| `MUI_SC_ASSETS` | 588 | 12 |  |  | `asset()` and its readers. |
| `MUI_USE_TOOLTIP` | 508 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_FONT_CACHE` | 476 | 156 |  |  | Faster text drawing. |
| `MUI_RT_THEME` | 472 | 0 |  |  | `theme` on `<mui>`. |
| `MUI_USE_TOGGLE` | 460 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_PROGRESS` | 436 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_TEXT_SPACING` | 424 | 8 |  |  | Letter spacing. |
| `MUI_CFG_BOUNCE` | 352 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_SPINNER` | 352 | 0 |  |  | The widget or option of the name. |
| `MUI_RT_HANDLERS` | 348 | 12 | MUI_RT_WATCH, MUI_SC_ATTACH | without the engine | `onclick` and the other handlers. The engine needs it. |
| `MUI_RT_TIMERS` | 348 | 292 |  |  | `after()`, `every()`, `cancel()`. |
| `MUI_CFG_BORDER` | 344 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_IMG_PALETTE` | 340 | 0 |  |  | The widget or option of the name. |
| `MUI_SC_ATTACH` | 336 | 0 |  |  | `e->on()` and `e->off()`. |
| `MUI_RT_SCRIPTS` | 320 | 300 | MUI_RT_TIMERS | without the engine | `<script>`. The engine needs it. |
| `MUI_CFG_IMG_ARGB` | 276 | 0 |  |  | The widget or option of the name. |
| `MUI_RT_STYLE_ATTRS` | 264 | 0 |  |  | `bg`, `color`, `radius` and the style attributes in markup. |
| `MUI_CFG_RLE_STOPS` | 216 | 164 |  |  | The widget or option of the name. |
| `MUI_CFG_IMG_ALPHA` | 212 | 0 |  |  | The widget or option of the name. |
| `MUI_SC_LISTS` | 212 | 0 |  |  | `e->items()` and chart points. |
| `MUI_CFG_FLEX_AUTOSIZE` | 196 | 0 |  |  | The widget or option of the name. |
| `MUI_RT_PROPS_EXTRA` | 196 | 16 |  |  | Reading a button's text, a progress value, and opacity from scripts. |
| `MUI_CFG_CLICK_UP` | 192 | 8 |  |  | Stopping a click from reaching parents. |
| `MUI_USE_SEPARATOR` | 192 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_FONT_KERNING` | 176 | 0 |  |  | The widget or option of the name. |
| `MUI_SC_ARRAYS` | 176 | 0 |  |  | Indexing arrays and copying structs. |
| `MUI_RT_IDS` | 168 | 0 |  | without the engine | `id` and finding elements. The engine needs it. |
| `MUI_RT_WATCH` | 168 | 4 |  |  | `bind`. |
| `MUI_CFG_FOCUS_OUTLINE` | 140 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_FLEX_WRAP` | 136 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_STATE_ANIM` | 124 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_PANEL_NONE` | 84 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_TOUCH_THROUGH` | 76 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_GRADIENT` | 44 | 0 |  |  | The widget or option of the name. |
| `MUI_RT_PERCENT` | 44 | 0 |  |  | `w="50%"`. |
| `MUI_CFG_AA` | 28 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_EASING_EXTRA` | 24 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_MULTITOUCH` | 16 | 4 |  |  | The widget or option of the name. |
| `MUI_CFG_SLIDE_OFF` | 0 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_LONG_PRESS` | 0 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_SWIPE` | 0 | 0 |  |  | The widget or option of the name. |

A tag costs between 0.2 and 2.9 kB, and registering only the tags that a product
uses is the biggest saving that loses nothing. `MUI_RT_PAGES` looks large because, in this
firmware, it also removes the only call that loads a screen, so the linker drops the
loader and every tag. Pages, the bundle reader, and navigation themselves cost about
1.5 kB in `tests/arm_sc`. `MUI_CFG_OBJ_STYLE` includes the
switches that need it. Every row is tag S.

## Text

| Text | Flash saved |  |
| --- | --- | --- |
| The status texts of the VM (`mui_sc_status_text()`) | 328 |  |
| The error texts of the loader (`mui_rt_error_text()`) | 180 |  |
| The names of the switches in a load error (`mui_rt_need_name()`) | 284 |  |
| The log text of the engine (`report()` and the start check) | 16 |  |
| All four together | 828 |  |

The texts are one function each, so a switch such as `MUI_RT_ERROR_TEXT=0` would
remove them. Effort: small (a few hours, one commit). Cost: errors show a number, not
a sentence.

## RAM

### Static RAM

| Symbol | Bytes | Tag |
| --- | --- | --- |
| memory | 1,024 | Set by the firmware: the script memory |
| g_vm | 456 | N for scripts |
| g_pool | 352 | S: `MUI_CFG_ANIM_MAX` |
| g_timer | 288 | S: `MUI_RT_TIMERS`, `MUI_RT_TIMER_MAX` |
| g_rle | 160 | S: `MUI_CFG_IMG_RLE` |
| g_hdr | 136 | S: `MUI_CFG_FONT_CACHE` |
| d | 132 | N |
| g_stack | 96 | S: `MUI_RT_PAGES`, `MUI_RT_NAV_DEPTH` |
| g_style | 64 | N |
| g_screen | 48 | N |
| bundle.0 | 48 | N |
| g_ops | 28 | N |
| object.0 | 24 | N |
| g_target | 24 | N |
| g_name | 24 | N |
| g_drv | 20 | N |
| g_pool | 16 | N: the screen pool's state |
| g_image | 8 | N |
| g_watch | 4 | N |
| g_ticks | 4 | N |
| g_texts | 4 | N |
| g_templates | 4 | N |
| g_target | 4 | N |
| g_tags | 4 | N |
| g_start | 4 | N |

The `memory` block is what the firmware gives to the VM (`mui_rt_sc_config_t.memory`):
1 KB here, for the globals, the stack frames, and the arrays of the scripts. `g_vm` is
the VM block. The `g_pool` of 352 B is the animation pool (`MUI_CFG_ANIM_MAX` slots),
and the `g_pool` of 16 B is the state of the screen pool. `g_timer` is the timers
(`MUI_RT_TIMER_MAX`), `g_stack` the page history (`MUI_RT_NAV_DEPTH`), and `g_hdr`
and `g_rle` the font and run-length caches. The C library has no RAM left: its
`stdio` tables (`__sf`, 312 B) and `_impure_data` came in only with `malloc()`.
There are no queues: events run at once, and the library keeps `MUI_CFG_DIRTY_MAX`
rectangles in the display structure (`d`).

### Every user of RAM

Each user is static, fixed when the firmware links; on the stack, while a load
runs; or in the pool, which holds the display's buffers from the start and the
page that is loaded. Only the page changes. The bytes are for `tests/arm_sc`.

| User | Bytes | Kind |
| --- | --- | --- |
| The fixed state of the library, the runtime, and the engine: the symbols above but `memory` and `bundle.0` | 2,176 | Static |
| The VM block (`memory`) and the bundle structure (`bundle.0`) | 1,072 | Static, the firmware's |
| The loader: the window, the frames, and its locals | about 550 | Stack, during a load |
| The display's band buffer: 128 pixels &times; 2 bytes &times; 8 lines, and its header | 2,052 | Pool, from `mui_init()` |
| The storage buffer of `mui_storage_init()` | 4 + its size | Pool, from the start; `arm_sc` has none |
| The page: its document, root, elements, ids, handlers, and texts | 280 | Pool, per screen |
| Rows and a palette copy while the core draws a scaled or compressed image | A row or two of the image, and 4 bytes a color of a palette in storage | The display's `work` buffer (`MUI_CFG_IMG_WORK`, on by default); the pool only if you give no buffer. `tests/arm_all` gives 640 bytes as `g_mui_work`, which the size tools report apart from RAM, like the pool. |

The pool of `arm_sc` holds 2,332 B of its 4,096 B.

### Per element, per screen, and per timer

These are the sizes of the structures, in bytes on a Cortex-M0+. A timer and an
animation slot are in static tables. The rest come from the screen's memory, as blocks:
see [The screen's memory](#the-screens-memory).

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
| A loaded screen (`struct mui_rt_doc`) | 24 |
| An element with an `id`, on top of the element | 12 |
| An element with handlers, on top of the element | 20 |
| A style record (`bg`, `color`, ...) | 68 |
| A timer | 36 |
| An animation slot | 44 |
| The VM (`struct mui_sc_vm`) | 456 |

A screen costs its structure, plus each element: its widget structure, plus 12 for an
`id`, plus 20 for handlers, plus 68 for a style. A `label` with an `id` and an `onclick`
costs 72 + 12 + 20 = 104 B, and its text is kept by the document.

### The screen's memory

Every block of a static screen costs its size rounded up to 4 bytes, and 4 bytes
of header: `block(n)` = 4 + `n` rounded up to 4. On a 64-bit host it is 8 + `n`
rounded up to 8. A static display and storage buffer have blocks of their own,
so size `MUI_RT_MEM_SCREEN_SIZE` for the largest page. With everything from one
heap, add the display and the storage buffer:

- **The display:** `block(stride × band_lines)`, where `stride` is the bytes of
  one line (`MUI_STRIDE(width)`). Twice that with `double_buffer`. None with a
  `framebuffer`.
- **The storage buffer:** `block(buf_size)`, with `buf_size` rounded down to 8, if
  you call `mui_storage_init()`.
- **The page:** `block(24)` for the document and `block(48)` for its root. Then,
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
the page of `arm_sc` is a document and its root (28 + 52), a `label` with an
`id` and its text "Hi" (76 + 20 + 8), and a `button` with its text and one
handler (60 + 8 + 28): 280 B. With the display from the same heap, it needs
2,332 B. Studio's build report gives this size for a project. To check it on the
board, load your largest page and read `mui_rt_mem_peak()`.

### Memory profiles

Each feature takes its memory statically or from your allocator; see
[Memory](RUNTIME.md#memory). Only the code of the chosen modes compiles in
`rt/src/mui_rt_mem.c`. `tests/arm_sc`, built in each profile by
`size_muis_constrained_m0`, `size_muis_m0`, `size_muis_dynamic_m0`, and
`size_muis_malloc_m0`. Static RAM leaves out the blocks, which the size tools
report apart by name (`g_mui_screen`, `g_mui_image`, `g_mui_display`,
`g_mui_storage`, `g_mui_script`, and the test's heap, `g_mui_pool`):

| Profile | Flash (B) | Static RAM (B) | Blocks (B) | What the difference is |
| --- | --- | --- | --- | --- |
| `CONSTRAINED` | 42,432 | 2,248 | 9,856 | The screen's free list, about 200 B, and the setup that places the bands and the image rows. No allocator links. |
| `STANDARD`, your functions | 42,500 | 2,268 | 9,216 | +68 B and +20 B: the calls to your allocator, the runtime's header on each screen block, and the function pointers, with the test's allocator, which is the smallest possible. A real heap adds its own code. |
| `DYNAMIC`, your functions | 42,488 | 2,268 | 4,096 | +56 B: as `STANDARD`, with the script block taken at `mui_rt_sc_start()` and the bands by `mui_init()`. |
| `STANDARD`, `malloc()` | 43,122 | 2,676 | 5,120 | +690 B and +428 B: newlib-nano's `malloc()`, `free()`, and `_sbrk()`, with their state. The heap is the linker's, and isn't counted. |

`arm_sc` doesn't read from storage, so its storage block links out. The script
block moved out of the static RAM in this commit: it was the firmware's array,
and it is now `g_mui_script`, which the tools report with the blocks. That is
why the RAM is 1,020 B lower than before.

A screen from your allocator takes 4 bytes more on each block than the formula's
`n`, for the runtime's header, plus the heap's own header.
`mui_rt_mem_peak()` counts the bytes asked for in a heap, and the blocks with
their headers in a static screen.

## Ideas that need work

These are not switches today. Each is tagged C.

| Idea | Flash saved | Effort | What you give up |
| --- | --- | --- | --- |
| Error and log text behind a switch | 0.8 kB (see Text) | Small | Readable errors |
| No `malloc()` | Done: 466 B of flash and 396 B of RAM in `tests/arm_sc`, with `CONSTRAINED`; see [Memory profiles](#memory-profiles) | | Nothing |
| Trusted image: skip the structure checks in `mui_sc_init()` | 0.3 to 0.5 kB | Small | A corrupt image can run |
| Shorter `run()`: merge the load and store opcodes, call helpers for the checks | 0.3 to 0.6 kB | Large: changes the bytecode | Nothing, but every test and golden file changes |
| A screen format that Studio resolves: typed fields instead of attribute names ([the loader study](LOADER_STUDY.md)) | Done: 4,012 B in `tests/arm_sc` | | Old screens and bundles, and your own tags must be ported |
| Link `flex` and `grid` only when you register them ([the loader study](LOADER_STUDY.md)) | Done: 2,048 B in `tests/arm_sc` | | Nothing |
