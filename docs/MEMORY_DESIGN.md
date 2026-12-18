# Memory design: static or dynamic for every consumer

Status: draft for review, written by the core and the runtime together. No code
follows this note until the Lead approves it.

This note proposes one way to choose, for each part of mUI that takes RAM,
whether its memory is placed when you build or taken while the product runs. It
covers the core, the runtime, and the script engine.

## Goals

- A very small microcontroller allocates nothing: every byte is placed when you
  build, and the firmware links no allocator.
- A large microcontroller can take everything from a heap, so screens grow as
  they need.
- A product can mix the two, such as animations and timers placed when you
  build, and screens from a heap.
- When everything is placed when you build, the mechanism itself costs no flash
  and no RAM.
- The lean core stays within its budget of 30,000 bytes.

## Who takes RAM

The following table lists every consumer. *Fixed* means one block whose size is
known when you build. *Per screen* means that the amount depends on the screen
that is loaded. *Per element* means one block for each widget or element. Sizes
are in bytes for a 32-bit target. The examples are from `tests/arm_sc`, a
128 × 64 RGB565 display on a Cortex-M0+.

| Consumer | Name | Kind | Size | Today |
| --- | --- | --- | --- | --- |
| Band buffers | `BANDS` | Fixed | `MUI_STRIDE(width)` × `band_lines`, twice with double buffering: 2,048 in `arm_sc` | `mui_malloc()` in `mui_init()` |
| Framebuffer | `FRAMEBUFFER` | Fixed | `MUI_STRIDE(width)` × `height` | Your pointer in `mui_display_t` |
| Storage buffer | `STREAM` | Fixed | The size that you pass to `mui_storage_init()` | `mui_malloc()` |
| Image work buffer | `IMAGE_WORK` | Fixed | The largest image's need, see [Memory](guide/04-core.md#memory) | Your pointer in `mui_display_t`, else `mui_malloc()` while it draws |
| Widgets | `OBJECTS` | Per element | 40 to 120 for each widget | `mui_malloc()` |
| Copied text | `OBJECTS` | Per element | The text and its zero | `mui_malloc()` in `mui_strdup()` |
| Text field and text area text | `OBJECTS` | Per element | The capacity that you give | `mui_malloc()` |
| Chart points | `OBJECTS` | Per element | points × series × 2 | `mui_malloc()` |
| Loaded page | `SCREEN` | Per screen | 24 for the document, 48 for its root | `mui_malloc()` in `mui_rt_load_screen()` |
| Runtime element records | `SCREEN` | Per element | An `id`: 12 + its length. Handlers: 20 + their names. A style: 68. Kept text (checkbox, radio, tooltip): 4 + the text and its zero. Rows of a list: 4 + 4 × rows + their bytes. Grid tracks: 4 + 2 × tracks | `mui_malloc()` |
| Template copies | `SCREEN` | Per element | The copy's elements and records, as above, while the copy exists | `mui_malloc()` when a script calls `template()` |
| Changed areas | none | Fixed | `MUI_CFG_DIRTY_MAX` × 8 | `.bss` |
| Animations | `ANIM` | Fixed | `MUI_CFG_ANIM_MAX` × 44: 352 | `.bss` |
| Compressed image stops | `RLE` | Fixed | 160 | `.bss` |
| Font header cache | `FONT_CACHE` | Fixed | `MUI_CFG_FONT_CACHE_FONTS` × the header: 136 | `.bss` |
| Loader window and frames | `LOADER` | Fixed, on the stack | `MUI_RT_WINDOW` (288) + 12 × (`MUI_RT_DEPTH_MAX` + 1) (204) + about 60 of locals: about 550 while a load runs, for a screen in storage that isn't mapped | Stack |
| Page names and the back stack | `NAV` | Fixed | (`MUI_RT_NAV_DEPTH` + 2) × `MUI_RT_PAGE_NAME`: 144 | `.bss` |
| Timers | `TIMERS` | Fixed | `MUI_RT_TIMER_MAX` × 36: 288 | `.bss` |
| Script VM state | `VM` | Fixed | 456 | `.bss` (`g_vm`) |
| Script VM block | `SCRIPT` | Fixed | The block that you give `mui_rt_sc_start()`: the globals, the frames, the arrays, 12 for each `persist` variable, and, for a bundle in storage that isn't mapped, the image's first part and one screen's code. `arm_sc` gives 1,024 | Your pointer |
| Persist values | none | Inside `SCRIPT` | 12 for each `persist` variable, after the globals. Your `load` and `save` hooks copy them; they have no buffer of their own | Inside the VM block |
| Log | none | None | No buffer: `print` formats into `MUI_SC_TEXT` (64) bytes on the stack and calls your hook | Stack |

Two groups stand out:

- **Fixed tables in `.bss`.** The changed areas, the animations, the stops, the
  caches, the back stack, the timers, and the VM state are already placed when
  you build, and each is small. A macro sets the count.
- **Blocks and per-element memory.** The band buffers, the storage buffer, the
  image work buffer, the script block, and everything per screen and per element
  are where the choice matters most. The note calls each one a *consumer*, with
  the name in the table.

## One mechanism

Each consumer has a mode, set with a macro when you build:

```c
#define MUI_MEM_DEFAULT     MUI_MEM_STATIC   /* the mode of a consumer that you don't name */
#define MUI_MEM_BANDS       MUI_MEM_STATIC
#define MUI_MEM_OBJECTS     MUI_MEM_HEAP     /* screens grow as they need */
#define MUI_MEM_OBJECTS_SIZE 0               /* ignored for HEAP */
```

The modes are the following:

| Mode | The memory | You give |
| --- | --- | --- |
| `MUI_MEM_STATIC` | An array in `.bss` that the library declares, of `MUI_MEM_<NAME>_SIZE` bytes | The size, when you build |
| `MUI_MEM_POOL` | A part of the one pool that you give with `mui_mem_pool()` | The pool, before `mui_init()` |
| `MUI_MEM_HEAP` | Your allocator from `mui_mem_heap()`, or `malloc()` with `MUI_CFG_STDLIB_ALLOC=1` | The functions, before `mui_init()` |

Inside the library, each consumer takes its memory through one internal call
that the mode resolves when you build. For a fixed consumer in `MUI_MEM_STATIC`,
the call is the address of its array, so no allocator code is linked. For a
per-element consumer in `MUI_MEM_STATIC`, the array is an arena, and the pool
code manages it, because widgets come and go in any order.

A mixed build is allowed: each consumer resolves on its own. A build with any
consumer in `POOL` needs `mui_mem_pool()`, and one with any in `HEAP` needs
`mui_mem_heap()` or `MUI_CFG_STDLIB_ALLOC=1`. `mui_init()` fails if a mode has no
source, so a missing call shows at start, not at the first load.

`mui_mem_usage(name, &used, &peak)` and a failure count come with the pool and
the heap, so the runtime sees every failure, whatever the mode. A load that runs
out fails with `MUI_RT_E_MEMORY` and frees what it took. The runtime checks the
count after each operation of a load, as it does today with its own count.

## What static means for screens

Screens are naturally dynamic: the number and the kind of widgets change from
page to page. In `MUI_MEM_STATIC`, `OBJECTS` and `SCREEN` are an arena of a fixed
number of bytes, sized when you build. Studio's build report gives the size for
the largest page. A fixed number of elements is not proposed, because widgets
differ in size, from 48 to 120 bytes, so a count would waste RAM or fail early,
and slabs per widget kind would need a count for each kind.

Pages swap one at a time, so the arena never holds two pages. The runtime frees
the old page before it loads the new one, and on a failed load it reloads the old
page. So the arena needs the largest page, plus the template copies that its
scripts make. `OBJECTS` and `SCREEN` should share one arena: a page's widgets and
its records are freed together, and two arenas would each need their own worst
case.

### The runtime's fixed tables (runtime proposal)

This part is the runtime's proposal, for the Lead to choose. The Lead's list asks
for a mode for every consumer, including the timers, the back stack, and the
animations. The runtime proposes that each of its fixed tables, `TIMERS`, `NAV`,
`VM`, and `LOADER`, also gets a mode, with `STATIC` as the default:

- **`STATIC`** is today's array in `.bss`, so the default costs nothing.
- **`POOL` or `HEAP`** takes the table when it is first used and frees it when it
  is no longer needed: the timers at the first `after()` or `every()`, the back
  stack at the first `mui_rt_navigate()`, and the VM state at
  `mui_rt_sc_start()`, freed at `mui_rt_sc_stop()`. A firmware that runs scripts
  only on some screens, or a large MCU that sizes everything at run time, gets
  the RAM back.
- **`LOADER`** has a fourth mode, `MUI_MEM_STACK`, the default. `STATIC` is a
  492-byte array, for a firmware with a small stack. `POOL` or `HEAP` takes it for
  the length of a load.
- **`SCRIPT`** in `STATIC` is an array of `MUI_MEM_SCRIPT_SIZE` bytes that the
  runtime declares. In `POOL` or `HEAP`, `mui_rt_sc_start()` takes
  `memory_size` bytes and `mui_rt_sc_stop()` frees them. A pointer in
  `mui_rt_sc_config_t.memory` still wins in every mode.

Each table that isn't `STATIC` costs about 20 to 30 bytes of flash for the
allocation and its check, and a 4-byte pointer, both to measure. Its count stays
a macro in every mode in the first step. Counts given at run time can follow.

The core's view is that the core's own fixed tables, `ANIM`, `RLE`,
`FONT_CACHE`, and the changed areas, stay in `.bss`: dynamic would save RAM only
while they are unused, and it adds code. The same rule can hold for them, at no
cost while they are `STATIC`. If the Lead prefers the core's view, all the fixed
tables stay in `.bss`, and only the blocks and the per-screen memory get modes.

## What it costs

The following are for a Cortex-M0+ at `-Os`. Both owners measure the estimates
before the code is accepted.

| Setup | Flash | RAM |
| --- | --- | --- |
| Every consumer `STATIC`, no arena | 0 for the mechanism | The arrays themselves |
| Any arena or `POOL` | 216 bytes of pool code, once, measured today in `rt/src/mui_rt_pool.c` | 4 or 8 bytes for each block, and 16 bytes of state |
| Any `HEAP` with your functions | Measured today in the runtime (`e7eb565`, `tests/arm_sc`): +24 bytes against the pool, with the smallest possible allocator | +16 bytes; 4 or 8 bytes for each block |
| `HEAP` with `malloc()` | Measured in `e7eb565`: +694 bytes against the pool, for newlib-nano's `malloc()`, `free()`, and `_sbrk()` | +424 bytes, and the C library's heap |
| Each runtime fixed table not `STATIC` | About 20 to 30 bytes, to measure | A 4-byte pointer, and the table only while it is used |

Note that an all-`STATIC` firmware with screens still links the pool code,
216 bytes, for the screen arena. Only a firmware with no screens, or one built
with every page compiled to C, avoids it.

The pool code moves from `rt/src/mui_rt_pool.c` into the core, in a file of its
own. Its body sits inside `#if` on the modes, so it compiles to nothing when no
consumer uses an arena or `POOL`. The size test sums every object in `src/`, so
a file that is only left out of the link isn't enough. So the lean core, which
uses neither, doesn't grow.

## Studio

**Project > Target** gets a **Memory** part:

- A table with one row for each consumer: its mode, its size, and the need that
  the build report computes, such as the largest page for `OBJECTS` and `SCREEN`,
  or the largest image for `IMAGE_WORK`.
- Three presets: **Nothing dynamic** (every consumer `STATIC`, sized from the
  report), **Pool** (one pool, sized from the report), and **Everything dynamic**
  (every consumer `HEAP`).

The exported `config.h` carries one `MUI_MEM_<NAME>` line and one size for each
consumer. In `POOL` mode, `ui_init()` gives the pool. In `HEAP` mode, the exported
C asks for your functions, or sets `MUI_CFG_STDLIB_ALLOC=1`.

### The consumer table

Studio reads the consumers from plain data, as it reads the tags, the switches,
the limits, and the presets in `mui_rt_target.h`, so that it has no list of its
own:

```c
typedef struct {
    const char *name;       /* "SCREEN", as in MUI_MEM_SCREEN */
    const char *owner;      /* "core", "runtime", or "engine" */
    const char *about;      /* what it holds, in plain words */
    uint8_t kind;           /* fixed, per screen, or per element */
    uint8_t modes;          /* the modes it allows: a bit for STATIC, POOL, HEAP, and STACK */
    uint8_t mode;           /* its default */
    const char *count;      /* the macro of its count, such as "MUI_RT_TIMER_MAX", or "" */
    uint16_t each;          /* bytes for each item of the count on a Cortex-M0+, or 0 */
    uint32_t bytes;         /* bytes at the defaults on a Cortex-M0+, or 0 if the project decides */
    const char *need;       /* what the build report computes for it: "page", "image", "band", or "" */
} mui_mem_consumer_t;
```

A test fails if a row's numbers differ from the code, as for the limits. The
build report then gives, for each placement, a total: the static RAM, the pool
to give, and the heap's peak. It also warns when a mode has no source, such as a
consumer in `POOL` with no pool.

## Migration

What exists today maps onto the model, and the old names go:

| Today | Becomes |
| --- | --- |
| `mui_rt_set_pool()` | `mui_mem_pool()`, in the core |
| `mui_rt_set_heap()` | `mui_mem_heap()`, in the core |
| `mui_set_allocator()` | `mui_mem_heap()` |
| `mui_rt_pool_usage()` | `mui_mem_usage()` |
| `mui_rt_pool_failures`, the runtime's count | The core's failure count, which loads check |
| `MUI_CFG_STDLIB_ALLOC` | Stays: it says what `HEAP` means when you give no functions |
| `mui_display_t.work` and `MUI_CFG_IMG_WORK` | `MUI_MEM_IMAGE_WORK`. The field stays for `POOL` and `HEAP` builds that place it themselves. |
| `mui_scan_t.work` | `MUI_MEM_IMAGE_WORK`, which must not be `HEAP` with scanout |
| `mui_rt_sc_config_t.memory` | `MUI_MEM_SCRIPT`; the field stays as an override |
| Studio's memory mode and image work buffer | The **Memory** table |

The defaults reproduce today's placement, so the first step changes no size:
`BANDS`, `STREAM`, `OBJECTS`, and `SCREEN` in `POOL`, and the rest in `STATIC`
(`LOADER` in `STACK`). Nothing is released yet, so the old names are removed,
not kept as wrappers.

Suggested order, each step small and measured:

1. The core adds `mui_mem_pool()`, `mui_mem_heap()`, `mui_mem_usage()`, and the
   failure count, and moves the pool code. The runtime drops its pool and checks
   the core's count.
2. The blocks: `BANDS`, `STREAM`, `IMAGE_WORK`, and `SCRIPT`.
3. The per-screen arena: `OBJECTS` and `SCREEN` in `STATIC`.
4. If the Lead agrees, the runtime's fixed tables, then the core's.
5. The consumer table, and Studio's **Memory** part.

## Open questions

- Should `FRAMEBUFFER` get a `STATIC` mode, or stay a pointer that you give? The
  runtime proposes `STATIC`, `POOL`, and `HEAP` for `SCRIPT`, with the pointer as
  an override.
- Does a failure count for each consumer cost too much RAM for the lean core?
  The runtime needs only one count for all of them.
- Do the fixed tables get modes (the runtime's proposal) or stay in `.bss` (the
  core's view)?
