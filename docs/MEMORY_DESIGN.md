# Memory design

Status: decided and built. This note says how mUI takes its RAM, and why. For how
to set it up, see [Memory](RUNTIME.md#memory) for the runtime and
[Memory](guide/04-core.md#memory) for the core.

## The plan

You own the memory. `mui_begin()` and `mui_rt_begin()` each take one structure, and
for each purpose you do one of two things:

- **Give a buffer.** The library uses it for that purpose only.
- **Leave it out, and give `alloc` and `free`.** The library calls them for what
  has no buffer.

| Purpose | Field | What it holds |
| --- | --- | --- |
| Screen | `memory.screen` | The widgets, element records, copied text, and template copies of the page that is shown |
| Bands | `memory.bands` | The lines being drawn |
| Image rows | `memory.images` | The rows of a compressed or scaled image while it draws |
| Storage | `memory.storage` | What is read ahead from external storage |
| Font cache | `memory.font_cache` | Glyphs of the fonts in external storage. With no buffer, there is no cache |
| Scripts | `script` of `mui_rt_app_t` | The variables and the stack of the scripts, and, from external storage, the code of one screen |

No macro chooses a mode or a size. A program without an allocator links none,
because nothing in the library names `malloc()`. If something has neither a buffer
nor an allocator, `mui_begin()` returns false, and the error handler gets
`MUI_ERR_NO_HEAP`.

Everything else is a fixed array sized by its own macro: the timers, the
animations, the page history, and the script engine's state. The limits table
lists each with its RAM per unit; see
[Shrink the limits](RUNTIME_TARGET.md#shrink-the-limits).

## How it works

The core asks for memory with a kind: `MUI_MEM_SCREEN` for widgets and their data,
and `MUI_MEM_IMAGE`, `MUI_MEM_DISPLAY`, `MUI_MEM_STORAGE`, or `MUI_MEM_SCRIPT`.
Screen memory comes from `memory.screen` if you gave it. The other kinds go to
`alloc`, unless their buffer is there.

### The screen's buffer keeps a free list

The screen can't hand out memory in one direction and reset it when the page
unloads, because a page frees and takes memory while it is shown. A label's text
is freed and copied on every write from a script, and a `bind` writes every 50 ms.
The rows of a list are replaced on every update, and a removed template copy frees
its widgets. Without reuse, one bound label would fill any buffer in seconds.

So the screen's buffer keeps a free list: first fit, with a header of one pointer's
size on each block, which joins free neighbors. It is internal: there is no call to
allocate from it, only `mui_mem_used()` and `mui_mem_peak()` to size it.

### The compiler sizes the scripts

The script compiler follows every call and stores the deepest stack in the script
image. So `mui_rt_sc_memory_size()` is exact, and the allocator gives the scripts
what they need and no more. Recursion counts up to the limit of the call depth. An
array whose size only the run knows, such as `int v[n]`, can't be counted, so the
image says that it has one, and `script_extra` is the room for it.

## What it costs

On a Cortex-M0+, `tests/arm_rt` with a label, a button, and scripts costs this
much. The RAM leaves out the memory that the program gives:

| Memory | Flash (B) | Static RAM (B) | Test |
| --- | --- | --- | --- |
| Buffers | 46,836 | 2,204 | `size_muis_m0` |
| An allocator | 46,876 | 2,208 | `size_muis_heap_m0` |

The 40 B are the test's allocator, the smallest that works. A real heap adds its
own code.

## Considered and rejected

- **A pool that you give, as the one allocator.** An earlier step had
  `mui_rt_set_pool()`, a block that the runtime ran as a heap for every feature.
  It is an allocator of mUI's own, where a product either has fixed buffers or
  already has an allocator. Only the screen's buffer keeps that code, internal, for
  the reason above.
- **A macro for each feature's mode and size, in three profiles.** This was built,
  and later replaced. A program had to know five modes, five sizes, and which setup
  call went with them, and a library built once couldn't serve two programs with
  different choices. Two structures say the same at run time.
- **One mode for all memory.** It made a board choose between all fixed and all
  allocated. For each purpose, a board can keep its bands fixed and allocate the
  screens.
- **A mode for every fixed table**, such as the timers, the page history, and the
  animations. A fixed table costs the same RAM whether it is used or not, so a mode
  for each adds an allocation and a check, and saves nothing. Lowering its macro
  gives the saving with no code.
