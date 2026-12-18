# Memory design

Status: decided and built. The core and the runtime wrote this note together;
the user chose the plan below.

This note says how mUI places the RAM that it takes, and why. For how to set it
up, see [Memory](RUNTIME.md#memory) for the runtime and
[Memory](guide/04-core.md#memory) for the core.

## The plan

mUI has two kinds of RAM, and each gets one rule:

- **Dynamic memory has one mode for everything.** `MUI_RT_MEM` chooses where
  it comes from when you build, and only that mode's code compiles.
- **Everything else is a fixed array**, sized by its own macro. To save RAM on a
  small board, you lower the macro.

| `MUI_RT_MEM` | Where the memory is | Call before `mui_init()` |
| --- | --- | --- |
| `MUI_RT_MEM_STATIC` | An arena of `MUI_RT_MEM_SIZE` bytes that the runtime declares. The firmware links no allocator, and every byte is placed when you build. | `mui_rt_set_arena()` |
| `MUI_RT_MEM_POOL`, the default | A block that you give, such as an array in a RAM bank of your choice. | `mui_rt_set_pool()` |
| `MUI_RT_MEM_HEAP` | Your functions, such as an RTOS's heap, or `malloc()` through `mui_rt_malloc` and `mui_rt_free`. Screens take what they need. | `mui_rt_set_heap()` |

In every mode, the runtime counts what is in use (`mui_rt_mem_usage()`), and a
load that runs out fails with `MUI_RT_E_MEMORY` and gives back everything that it
took. A firmware with the core alone keeps `mui_set_allocator()`, and
`MUI_CFG_STDLIB_ALLOC` stays the core's switch for it. The pool code stays in the
runtime.

## Who takes RAM

**The dynamic memory** is everything whose size depends on the screen, or that
the core takes once at start:

- The display's band buffers, which `mui_init()` takes.
- The storage buffer, which `mui_storage_init()` takes.
- The rows of a compressed or scaled image, while it draws, unless you give a
  work buffer in `mui_display_t`.
- Each screen's widgets, element records, copied text, chart points, and the
  copies of templates that its scripts make.

Pages swap one at a time, so the memory needs the display, the storage buffer, and
the largest page with its template copies. Studio's build report gives the size.
A fixed count of elements was not chosen, because widgets differ in size, from 48
to 120 bytes, so a count would waste RAM or fail early.

**The fixed arrays** are the changed areas, the animations, the compressed image
stops, the font cache, the page history and names, the timers, the script
engine's state and stack, and the loader's window and frames on the stack. The
limits table, `mui_rt_target_limits()`, lists each macro with where one more unit
takes RAM and how many bytes, measured on a Cortex-M0+. See
[Shrink the limits](RUNTIME_TARGET.md#shrink-the-limits).

The script engine's block stays a pointer that you give in
`mui_rt_sc_config_t.memory`, so you place it as you place a pool.

## What it costs

On a Cortex-M0+, `tests/arm_sc` costs this much, without the 4 KB of memory that
its screens use:

| `MUI_RT_MEM` | Flash (B) | Static RAM (B) |
| --- | --- | --- |
| `STATIC` | 42,244 | 3,268 |
| `POOL` | 42,276 | 3,268 |
| `HEAP`, your functions | 42,276 | 3,276 |
| `HEAP`, `mui_rt_malloc` | 42,914 | 3,684 |

The pool code is 216 bytes, and `STATIC` and `POOL` share it. See
[A pool or a heap](RUNTIME_SIZE_BREAKDOWN.md#a-pool-or-a-heap) for what each
difference is.

## Considered and rejected: a mode for each consumer

The first draft gave every consumer its own mode, `MUI_MEM_<NAME>`, with
`STATIC`, `POOL`, or `HEAP` for the band buffers, the storage buffer, the screens,
the timers, the page history, the animations, and the rest. A table of consumers
would have told Studio each one's mode and size.

The user chose the plan above instead, for this reason: a fixed table costs the
same RAM whether it is used or not, so a dynamic mode for each table adds code, an
allocation and a check for each, and saves nothing. RAM is saved only while a table is
unused, and on a board with one firmware the worst case must fit anyway. The
dynamic memory already shares one mode, so a mode for each of its parts would
need one size for each, where one block for all of them needs one size for the
sum. Lowering a fixed array's macro gives the same saving with no code.
