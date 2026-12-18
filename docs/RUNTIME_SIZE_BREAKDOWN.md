# Size breakdown of the runtime

This page measures what the runtime costs on a Cortex-M0+, so that you can decide
what to remove. Nothing here is estimated: each number comes from a build.

- Date: 2026-12-18
- Commit: `6ea2ceb`
- Compiler: GCC 13.3.1 (`arm-none-eabi-gcc`), `-mcpu=cortex-m0plus -mthumb -Os
  -ffunction-sections -fdata-sections`, linked with `--gc-sections`, newlib-nano
- Firmware: `tests/arm_sc/main.c` for the totals, layers, files, and symbols (a
  scripted screen from a bundle, two tags: `label` and `button`, and 1 KB of script
  memory), and `tests/arm_all/main.c` for the switches (every tag registered)

Since this measurement, the loader no longer links `flex` and `grid` unless you
register `row`, `column`, or `grid`: the full build is 46,426 B. The current totals
are in [the language reference](RUNTIME_LANGUAGE.md).

To reproduce all the tables, run one command from the root of the repository. It takes
about 3 minutes:

```powershell
python rt/tools/size_breakdown.py --gcc-prefix PATH/arm-none-eabi- --out out/size
```

The tool writes `out/size/breakdown.md`, which holds the same tables without the
tags. Flash is code, constants, and initialized data. RAM is initialized data and
`bss`: the static RAM that the firmware has before it loads a screen.

Each line has a tag:

- **N**: needed in any build.
- **S**: optional with a switch that exists today.
- **C**: could be made optional. The line says how, and the effort.

## Totals

| Build | Flash (B) | RAM (B) | Code and constants | Data | Bss |
| --- | --- | --- | --- | --- | --- |
| full | 48,474 | 3,644 | 48,262 | 212 | 3,432 |
| lean | 46,618 | 3,620 | 46,406 | 212 | 3,408 |
| full, no float | 43,314 | 3,644 | 43,102 | 212 | 3,432 |
| lean, no float | 41,290 | 3,620 | 41,078 | 212 | 3,408 |

"Lean" turns off `MUI_SC_ASSETS`, `MUI_RT_PROPS_EXTRA`, `MUI_RT_WATCH`,
`MUI_RT_THEME`, `MUI_CFG_PANEL_NONE`, `MUI_CFG_TOUCH_THROUGH`, `MUI_CFG_CLICK_UP`,
and `MUI_CFG_SLIDE_OFF`. The test firmware has no `float` in its script, so
"no float" shows what `MUI_SC_FLOAT=0` saves: 5,160 B.

## By layer

| Layer | Code | Constants | Data | Bss | Flash |
| --- | --- | --- | --- | --- | --- |
| core | 16,572 | 544 | 121 | 926 | 17,237 |
| muis | 11,284 | 351 | 0 | 491 | 11,635 |
| runtime | 10,300 | 404 | 0 | 547 | 10,704 |
| libraries | 6,426 | 136 | 80 | 361 | 6,642 |
| strings | 0 | 1,656 | 0 | 0 | 1,656 |
| firmware | 152 | 401 | 0 | 1,072 | 553 |

- **core** is the library: the object tree, drawing, 2D, the display, images, fonts,
  and the widgets that the two registered tags use.
- **runtime** is the loader: `mui_rt.c`, the bundle reader, assets, navigation,
  properties, tags, and timers.
- **muis** is the interpreter: the VM (`mui_sc_vm.c`) and the engine (`mui_rt_sc.c`).
- **libraries** is what the linker takes from the C library and `libgcc`: soft float
  (`__aeabi_fadd`, `fsub`, `fmul`, `fdiv`, and the compare and convert routines, about
  5.2 kB with the VM's own float code), integer divide (`__divsi3`, `__udivsi3`: the
  Cortex-M0+ has no divide instruction), `malloc` and `free` (about 0.7 kB), the
  `stdio` tables that the start-up code pulls in (`__sf`, 312 B of RAM), `memcpy`,
  `memmove`, `memset`, `memcmp`, `memchr`, `strcmp`, `strncmp`, `strlen`, `strchr`, and
  `strcpy`. The engine uses no `printf()` or `strtol()`.
- **strings** is the text of every file, merged by the linker: names of
  attributes, error and log texts, and switch names.
- **firmware** is the test's `main.c`: its 389-byte bundle, the display, and the
  script memory.

## By source file

Files under 100 B are left out. The constants of a file don't include its strings, which have a row of their own: the linker merges equal strings of all files, so no file's share is known.

| File | Layer | Code | Constants | Data | Bss | Flash | Tag |
| --- | --- | --- | --- | --- | --- | --- | --- |
| mui_sc_vm | muis | 9,024 | 212 | 0 | 0 | 9,236 | N for the interpreter. S: `MUI_SC_FLOAT`, `MUI_SC_STRINGS`, `MUI_SC_TEMPLATES`, `MUI_SC_ATTACH`, `MUI_SC_LISTS`, `MUI_SC_ARRAYS`, `MUI_SC_ASSETS` remove 9.0 kB of it in sum. C: shorten `run()` (see [Ideas](#ideas-that-need-work)) |
| mui_rt | runtime | 6,988 | 216 | 0 | 63 | 7,204 | N for the loader. S: `MUI_RT_STYLE_ATTRS`, `MUI_RT_CLASSES`, `MUI_RT_PERCENT`, `MUI_RT_THEME`, `MUI_RT_IDS`, `MUI_RT_HANDLERS`. C: a screen format that Studio resolves (see [the loader study](LOADER_STUDY.md)) |
| mui_obj | core | 2,900 | 384 | 112 | 34 | 3,396 | N. S: `MUI_CFG_KINETIC`, `MUI_CFG_MULTITOUCH`, `MUI_CFG_CLICK_UP` |
| mui_image | core | 2,956 | 0 | 0 | 311 | 2,956 | S: `MUI_USE_IMAGE`, `MUI_CFG_IMG_*`. N for text drawing: glyph and font code is in this file |
| mui_draw | core | 2,600 | 0 | 0 | 0 | 2,600 | N |
| mui_rt_sc | muis | 2,260 | 139 | 0 | 491 | 2,399 | N for the engine. S: `MUI_RT_TIMERS`, `MUI_SC_ATTACH`, `MUI_SC_LISTS`, `MUI_SC_TEMPLATES` |
| mui_2d | core | 2,392 | 0 | 1 | 29 | 2,393 | N |
| mui_display | core | 1,796 | 0 | 0 | 138 | 1,796 | N |
| strings of all files, merged | strings | 0 | 1,656 | 0 | 0 | 1,656 | N: the linker merges the strings of every file into one block, so no file's share is known. C: shorter texts (see [Text](#text)) |
| libgcc.a(subsf3.o) | libraries | 1,224 | 0 | 0 | 0 | 1,224 | S: `MUI_SC_FLOAT` |
| libgcc.a(addsf3.o) | libraries | 996 | 0 | 0 | 0 | 996 | S: `MUI_SC_FLOAT` |
| flex | core | 938 | 32 | 0 | 0 | 970 | S: `MUI_USE_FLEX`. C: the loader links it even when you don't register the tag (see [the loader study](LOADER_STUDY.md)) |
| mui_rt_props | runtime | 896 | 0 | 0 | 4 | 896 | N for scripts. S: `MUI_RT_PROPS_EXTRA` (196 B) |
| mui_rt_bundle | runtime | 836 | 0 | 0 | 4 | 836 | S: `MUI_RT_PAGES` |
| libgcc.a(mulsf3.o) | libraries | 692 | 0 | 0 | 0 | 692 | S: `MUI_SC_FLOAT` |
| libgcc.a(divsf3.o) | libraries | 556 | 124 | 0 | 0 | 680 | S: `MUI_SC_FLOAT` |
| grid | core | 634 | 32 | 0 | 0 | 666 | S: `MUI_USE_GRID`. C: the loader links it even when you don't register the tag (see [the loader study](LOADER_STUDY.md)) |
| mui_rt_nav | runtime | 624 | 0 | 0 | 170 | 624 | S: `MUI_RT_PAGES` |
| mui_asset | core | 584 | 0 | 0 | 42 | 584 | N for fonts and images from storage |
| mui_rt_tags | runtime | 440 | 128 | 0 | 0 | 568 | N for the tags that you register. S: `MUI_USE_*` |
| label | core | 530 | 32 | 0 | 0 | 562 | S: `MUI_USE_LABEL` |
| main | firmware | 152 | 401 | 0 | 1,072 | 553 | The firmware: its bundle (389 B), 1 KB of script memory, and the display |
| button | core | 466 | 32 | 0 | 0 | 498 | S: `MUI_USE_BUTTON` |
| libgcc.a(_divsi3.o) | libraries | 468 | 0 | 0 | 0 | 468 | N: integer divide for a CPU without a divide instruction |
| mui_anim | core | 436 | 0 | 0 | 352 | 436 | S: `MUI_CFG_ANIM` |
| libc_nano.a(libc_a-mallocr.o) | libraries | 324 | 0 | 0 | 8 | 324 | S: `MUI_CFG_STDLIB_ALLOC=0` and your own allocator |
| mui_rt_script | runtime | 296 | 0 | 0 | 294 | 296 | S: `MUI_RT_TIMERS`, `MUI_RT_SCRIPTS` |
| libgcc.a(_udivsi3.o) | libraries | 276 | 0 | 0 | 0 | 276 | N: as above |
| mui_sys | core | 202 | 0 | 8 | 20 | 210 | N |
| mui_rt_assets | runtime | 188 | 0 | 0 | 12 | 188 | S: `MUI_SC_ASSETS` |
| panel | core | 138 | 32 | 0 | 0 | 170 | S: `MUI_USE_PANEL` |
| libgcc.a(floatsisf.o) | libraries | 160 | 0 | 0 | 0 | 160 | N: a library routine that the code above needs |
| libc_nano.a(libc_a-freer.o) | libraries | 148 | 0 | 0 | 0 | 148 | S: as above |
| libgcc.a(gesf2.o) | libraries | 144 | 0 | 0 | 0 | 144 | N: a library routine that the code above needs |
| libgcc.a(lesf2.o) | libraries | 144 | 0 | 0 | 0 | 144 | N: a library routine that the code above needs |
| libgcc.a(floatunsisf.o) | libraries | 140 | 0 | 0 | 0 | 140 | N: a library routine that the code above needs |
| crt0 | libraries | 128 | 8 | 0 | 0 | 136 | N: a library routine that the code above needs |
| libgcc.a(_arm_cmpsf2.o) | libraries | 116 | 0 | 0 | 0 | 116 | N: a library routine that the code above needs |

## Top 40 symbols

| Symbol | Bytes | Kind | Tag |
| --- | --- | --- | --- |
| run.constprop.0 | 5,720 | code | N. C: see Ideas |
| screen_read | 3,656 | code | N. S: attribute groups. C: typed binary screens |
| __aeabi_fsub | 1,224 | code | S: `MUI_SC_FLOAT` |
| memory | 1,024 | bss | Set by the firmware: the script memory |
| __aeabi_fadd | 994 | code | S: `MUI_SC_FLOAT` |
| layout | 856 | code | S: `MUI_USE_FLEX`, `MUI_USE_GRID` |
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
| mui_rt_add | 420 | code | N |
| layout | 418 | code | S: `MUI_USE_FLEX`, `MUI_USE_GRID` |
| app | 389 | const | The firmware's bundle |
| mui_draw_box | 376 | code | N |
| g_pool | 352 | bss | S: `MUI_CFG_ANIM_MAX` |
| draw_to | 332 | code | N |
| blit | 330 | code | N |
| mui_2d_blend_mask | 320 | code | N |
| glyph_read | 320 | code | N |
| __sf | 312 | bss | C: own start-up code |
| font_info | 304 | code | N |
| g_timer | 288 | bss | S: `MUI_RT_TIMERS`, `MUI_RT_TIMER_MAX` |
| mui_rt_prop_get | 284 | code | N |
| mui_sc_enter | 280 | code | N |
| mui_rt_on | 280 | code | N |
| mui_2d_blit_indexed | 272 | code | N |
| __udivsi3 | 266 | code | N |
| mui_init | 260 | code | N |

## Switches, one at a time

The firmware is `tests/arm_all` (every tag registered, with the engine; 77,658 B of flash, 3,688 B of RAM). Flash and RAM are what turning the switch off saves. "Also off" lists the switches that need it.

| Switch | Flash saved | RAM saved | Also off | Note | What you give up |
| --- | --- | --- | --- | --- | --- |
| `MUI_RT_PAGES` | 6,728 | 192 |  | without the engine; the firmware then loads no screen, so this includes the loader and every tag | Named pages, `goto`, `back`, and loading screens from a bundle. The engine needs it. |
| `MUI_SC_FLOAT` | 5,160 | 0 |  |  | The `float` type. |
| `MUI_USE_IMAGE` | 3,364 | 164 | MUI_CFG_IMG_NINE, MUI_CFG_IMG_RLE, MUI_CFG_IMG_SCALE |  | The `<image>` tag and image drawing. |
| `MUI_CFG_OBJ_STYLE` | 3,076 | 4 | MUI_CFG_BORDER, MUI_CFG_SHADOW, MUI_RT_CLASSES, MUI_RT_STYLE_ATTRS |  | Per-element style: `bg`, `color`, borders, shadows, classes. |
| `MUI_USE_TEXTAREA` | 2,904 | 16 |  |  | The widget or option of the name. |
| `MUI_USE_LABEL` | 2,404 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_LISTBOX` | 2,372 | 0 | MUI_USE_COMBOBOX |  | The widget or option of the name. |
| `MUI_USE_CHART` | 2,036 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_FLEX` | 1,768 | 0 | MUI_CFG_FLEX_WRAP |  | The widget or option of the name. |
| `MUI_USE_SCROLLBAR` | 1,760 | 0 |  |  | The widget or option of the name. |
| `MUI_SC_STRINGS` | 1,680 | 0 |  |  | `print`, `format`, and the string functions. |
| `MUI_USE_BUTTON` | 1,628 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_KEYBOARD` | 1,616 | 0 |  |  | The widget or option of the name. |
| `MUI_RT_STYLE_ATTRS` | 1,464 | 0 | MUI_RT_CLASSES |  | `bg`, `color`, `radius` and the style attributes in markup. |
| `MUI_USE_GRID` | 1,432 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_PANEL` | 1,424 | 8 | MUI_CFG_PANEL_NONE |  | The widget or option of the name. |
| `MUI_USE_ROLLER` | 1,384 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_SHADOW` | 1,316 | 0 |  |  | `shadow`. |
| `MUI_USE_ARC` | 1,312 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_KINETIC` | 1,300 | 0 |  |  | Flick scrolling. |
| `MUI_CFG_IMG_SCALE` | 1,180 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_IMG_NINE` | 1,176 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_TABVIEW` | 1,124 | 8 |  |  | The widget or option of the name. |
| `MUI_SC_TEMPLATES` | 1,020 | 12 |  |  | `template()` and its copies. |
| `MUI_USE_SCROLLVIEW` | 980 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_DIALOG` | 956 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_CHECKBOX` | 944 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_IMG_RLE` | 936 | 164 |  |  | The widget or option of the name. |
| `MUI_CFG_ANIM` | 920 | 352 | MUI_CFG_EASING_EXTRA, MUI_CFG_STATE_ANIM |  | `animate()` and fades. |
| `MUI_USE_TEXTFIELD` | 916 | 16 |  |  | The widget or option of the name. |
| `MUI_RT_CLASSES` | 900 | 0 |  |  | `<style>` rules and `class`. |
| `MUI_USE_COMBOBOX` | 892 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_SLIDER` | 796 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_RADIO` | 764 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_OPACITY` | 636 | 4 |  |  | `opacity`. |
| `MUI_CFG_STDLIB_ALLOC` | 634 | -7,784 |  |  | Nothing: you supply an allocator. The RAM figure is the test firmware's own pool of 8 KB, not a cost of the library. |
| `MUI_SC_ASSETS` | 608 | 12 |  |  | `asset()` and its readers. |
| `MUI_RT_SCRIPTS` | 588 | 304 | MUI_RT_TIMERS | without the engine | `<script>`. The engine needs it. |
| `MUI_RT_THEME` | 572 | 0 |  |  | `theme` on `<mui>`. |
| `MUI_USE_TOOLTIP` | 564 | 0 |  |  | The widget or option of the name. |
| `MUI_RT_HANDLERS` | 540 | 12 | MUI_RT_WATCH, MUI_SC_ATTACH | without the engine | `onclick` and the other handlers. The engine needs it. |
| `MUI_CFG_FONT_CACHE` | 476 | 156 |  |  | Faster text drawing. |
| `MUI_USE_TOGGLE` | 472 | 0 |  |  | The widget or option of the name. |
| `MUI_USE_PROGRESS` | 452 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_TEXT_SPACING` | 424 | 8 |  |  | Letter spacing. |
| `MUI_USE_SPINNER` | 392 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_BORDER` | 364 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_BOUNCE` | 352 | 0 |  |  | The widget or option of the name. |
| `MUI_RT_TIMERS` | 348 | 292 |  |  | `after()`, `every()`, `cancel()`. |
| `MUI_CFG_IMG_PALETTE` | 340 | 0 |  |  | The widget or option of the name. |
| `MUI_SC_ATTACH` | 324 | 0 |  |  | `e->on()` and `e->off()`. |
| `MUI_CFG_IMG_ARGB` | 276 | 0 |  |  | The widget or option of the name. |
| `MUI_RT_IDS` | 264 | 0 |  | without the engine | `id` and finding elements. The engine needs it. |
| `MUI_CFG_FLEX_AUTOSIZE` | 244 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_RLE_STOPS` | 216 | 164 |  |  | The widget or option of the name. |
| `MUI_CFG_IMG_ALPHA` | 212 | 0 |  |  | The widget or option of the name. |
| `MUI_SC_LISTS` | 212 | 0 |  |  | `e->items()` and chart points. |
| `MUI_USE_SEPARATOR` | 200 | 0 |  |  | The widget or option of the name. |
| `MUI_RT_PROPS_EXTRA` | 196 | 16 |  |  | Reading a button's text, a progress value, and opacity from scripts. |
| `MUI_SC_ARRAYS` | 196 | 0 |  |  | Indexing arrays and copying structs. |
| `MUI_CFG_CLICK_UP` | 192 | 8 |  |  | Stopping a click from reaching parents. |
| `MUI_CFG_FONT_KERNING` | 176 | 0 |  |  | The widget or option of the name. |
| `MUI_RT_WATCH` | 172 | 4 |  |  | `bind`. |
| `MUI_CFG_FLEX_WRAP` | 144 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_FOCUS_OUTLINE` | 140 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_TOUCH_THROUGH` | 132 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_STATE_ANIM` | 124 | 0 |  |  | The widget or option of the name. |
| `MUI_CFG_PANEL_NONE` | 108 | 0 |  |  | The widget or option of the name. |
| `MUI_RT_PERCENT` | 108 | 0 |  |  | `w="50%"`. |
| `MUI_CFG_GRADIENT` | 44 | 0 |  |  | The widget or option of the name. |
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
| The status texts of the VM (`mui_sc_status_text()`) | 320 |  |
| The error texts of the loader (`mui_rt_error_text()`) | 200 |  |
| The names of the switches in a load error (`mui_rt_need_name()`) | 308 |  |
| The log text of the engine (`report()` and the start check) | 16 |  |
| All four together | 860 |  |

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
| __sf | 312 | C: own start-up code |
| g_timer | 288 | S: `MUI_RT_TIMERS`, `MUI_RT_TIMER_MAX` |
| g_rle | 160 | S: `MUI_CFG_IMG_RLE` |
| g_hdr | 136 | S: `MUI_CFG_FONT_CACHE` |
| d | 132 | N |
| g_stack | 96 | S: `MUI_RT_PAGES`, `MUI_RT_NAV_DEPTH` |
| _impure_data | 76 | N |
| g_style | 64 | N |
| g_screen | 48 | N |
| bundle.0 | 48 | N |
| g_ops | 28 | N |
| object.0 | 24 | N |
| g_target | 24 | N |
| g_name | 24 | N |
| g_drv | 20 | N |
| g_image | 8 | N |
| heap_end.0 | 4 | N |
| g_watch | 4 | N |
| g_ticks | 4 | N |
| g_texts | 4 | N |
| g_templates | 4 | N |
| g_target | 4 | N |

The `memory` block is what the firmware gives to the VM (`mui_rt_sc_config_t.memory`):
1 KB here, for the globals, the stack frames, and the arrays of the scripts. `g_vm` is
the VM block. `g_pool` is the animation pool (`MUI_CFG_ANIM_MAX` slots), `g_timer` the
timers (`MUI_RT_TIMER_MAX`), `g_stack` the page history (`MUI_RT_NAV_DEPTH`), and
`g_hdr` and `g_rle` the font and run-length caches. `__sf` and `_impure_data` belong to
the C library. There are no queues: events run at once, and the library keeps
`MUI_CFG_DIRTY_MAX` rectangles in the display structure (`d`).

### Per element, per screen, and per timer

These come from the heap that you give the library (`malloc` or `mui_set_allocator()`),
and they are in bytes on a Cortex-M0+.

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
| A loaded screen (`struct mui_rt_doc`) | 40 |
| An element with an `id`, on top of the element | 12 |
| An element with handlers, on top of the element | 20 |
| A style record (`bg`, `color`, ...) | 68 |
| A script block, without its text | 24 |
| A timer | 36 |
| An animation slot | 44 |
| The VM (`struct mui_sc_vm`) | 456 |

A screen costs its structure, plus each element: its widget structure, plus 12 for an
`id`, plus 20 for handlers, plus 68 for a style. A `label` with an `id` and an `onclick`
costs 72 + 12 + 20 = 104 B, and its text is kept by the document.

## Ideas that need work

These are not switches today. Each is tagged C.

| Idea | Flash saved | Effort | What you give up |
| --- | --- | --- | --- |
| Error and log text behind a switch | 0.8 kB (see Text) | Small | Readable errors |
| Own start-up code instead of the library's | about 0.4 kB flash, 0.4 kB RAM (`stdio` tables) | Small, in your firmware | Nothing |
| Trusted image: skip the structure checks in `mui_sc_init()` | 0.3 to 0.5 kB | Small | A corrupt image can run |
| Shorter `run()`: merge the load and store opcodes, call helpers for the checks | 0.3 to 0.6 kB | Large: changes the bytecode | Nothing, but every test and golden file changes |
| A screen format that Studio resolves: typed fields instead of attribute names ([the loader study](LOADER_STUDY.md)) | 5.1 kB measured, 1.5 to 2 kB more with every tag | 14 to 18 days: a new screen format and every tag | Old screens and bundles, and your own tags must be ported |
| Link `flex` and `grid` only when you register them ([the loader study](LOADER_STUDY.md)) | Done: 2,048 B in `tests/arm_sc` | | Nothing |
