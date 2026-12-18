# Memory design

Status: decided and built. The core and the runtime wrote this note together;
the user chose the plan below.

This note says how mUI places the RAM that it takes, and why. For how to set it
up, see [Memory](RUNTIME.md#memory) for the runtime and
[Memory](guide/04-core.md#memory) for the core.

## The plan

mUI doesn't bring an allocator of its own for you to call. Each feature whose
memory depends on the content, or is large, takes it in one of two ways:

- **Static:** a block that the runtime declares, sized by a macro when you
  build. Nothing is allocated.
- **Allocated:** your allocator, through `mui_rt_set_heap()`, or `malloc()` on
  a PC.

| Feature | Macro | What it holds |
| --- | --- | --- |
| Screen | `MUI_RT_MEM_SCREEN` | The widgets, element records, copied text, and template copies of the page that is shown |
| Image rows | `MUI_RT_MEM_IMAGE` | The rows of a compressed or scaled image while it draws |
| Display | `MUI_RT_MEM_DISPLAY` | The band buffers |
| Storage | `MUI_RT_MEM_STORAGE` | The buffer that assets in storage read through |
| Script | `MUI_RT_MEM_SCRIPT` | The script engine's block, with the `persist` values inside it |

Each is `MUI_RT_MEM_STATIC` or `MUI_RT_MEM_ALLOC`, and each has a size,
`MUI_RT_MEM_<FEATURE>_SIZE`. Everything else is a fixed array sized by its own
macro: the timers, the animations, the page history, the font cache, the
compressed image stops, and the script engine's state. The limits table lists
each with its RAM per unit; see
[Shrink the limits](RUNTIME_TARGET.md#shrink-the-limits).

### Profiles

`MUI_RT_MEM_PROFILE` sets all five at once, and a feature's own macro overrides
it. The profiles are also data, `mui_rt_target_mem_profiles()`, which Studio
reads.

| Profile | Screen and image rows | Display, storage, and script |
| --- | --- | --- |
| `MUI_RT_MEM_STANDARD`, the default | Allocated | Static |
| `MUI_RT_MEM_CONSTRAINED` | Static | Static |
| `MUI_RT_MEM_DYNAMIC` | Allocated | Allocated |

Standard is the default because it puts each feature where its size is known.
The display, storage, and script blocks are the same size from start to end, so
a static block costs nothing over a heap and can't fragment or run out later.
Screens differ from page to page, so a heap shares their memory with the rest of
the product, and nobody has to size the largest page by hand. A board with no
heap chooses Constrained in one line. A board that sets no allocator with
Standard gets `MUI_ERR_NO_HEAP` from `mui_rt_mem_setup()`, which names the fix.

## How it works

The core asks for memory with a kind: `MUI_MEM_SCREEN` for widgets and their
data, and `MUI_MEM_IMAGE`, `MUI_MEM_DISPLAY`, or `MUI_MEM_STORAGE`. The hook of
`mui_set_allocator()` gets the kind, so `mui_rt_mem_setup()` sends each kind to
its feature's place. A static display, image rows, or storage buffer never
reaches the hook: the runtime gives its block to the core, in
`mui_display_t.bands` and `work`, and to `mui_storage_init()`. The core alone,
without the runtime, keeps one hook for every kind.

### The static screen keeps a free list

A static screen can't hand out memory in one direction and reset it when the
page unloads, because a page frees and takes memory while it is shown. A label's
text is freed and copied on every write from a script, and a `bind` writes
every 50 ms; the rows of a list are replaced on every update; and a removed
template copy frees its widgets. Without reuse, one bound label would fill any
block in seconds.

So the screen's block keeps a free list: first fit, with a header of 4 bytes on
each allocation, which joins free neighbors. It is about 200 bytes of code, and
it is internal: there is no call to allocate from it, only `mui_rt_mem_peak()`
to size it.

## What it costs

On a Cortex-M0+, `tests/arm_sc` costs this much in each profile, without the
blocks:

| Profile | Flash (B) | Static RAM (B) |
| --- | --- | --- |
| `CONSTRAINED` | 42,432 | 2,248 |
| `STANDARD`, your functions | 42,500 | 2,268 |
| `DYNAMIC`, your functions | 42,488 | 2,268 |
| `STANDARD`, `malloc()` | 43,122 | 2,676 |

See [Memory profiles](RUNTIME_SIZE_BREAKDOWN.md#memory-profiles) for what each
difference is.

## Considered and rejected

- **A pool that you give, as the one allocator.** An earlier step had
  `mui_rt_set_pool()`, a block that the runtime ran as a heap for every
  feature. The user rejected it: it is an allocator of mUI's own, where a
  product either places a block when it builds or already has an allocator.
  Only the static screen keeps that code, internal, for the reason above.
- **One mode for all memory.** It made a board choose between all static and
  all allocated. Per feature, a board can keep its fixed blocks static and
  allocate only the screens, which is the default.
- **A mode for every fixed table**, such as the timers, the page history, and
  the animations. A fixed table costs the same RAM whether it is used or not, so
  a mode for each adds an allocation and a check, and saves nothing. Lowering
  its macro gives the saving with no code.
