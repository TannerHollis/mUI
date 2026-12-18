# Compiled screens, the bundle, and script scopes

**Status: stages 1 to 4 are built.** See [Stages](#stages). For the
language, see [A typed script language and a screen bundle](SCRIPT_LANGUAGE_DESIGN.md).

Built: the writer (`rt/tools/mui_bundle_write.c`), the reader
(`mui_bundle_check()` and `mui_bundle_find()` in `mui/mui_bundle.h`),
`mui_rt_set_bundle()`, which makes `mui_rt_navigate()` load screens from the
bundle, in memory or in external storage, and the compiled screen, which is the only
form of a screen that the board loads.

A project has three outputs:

| Output | Runtime on the board |
|---|---|
| Plain C, for a static UI | None |
| Embedded bundle: `const` arrays in C | Yes |
| Binary bundle: one `.bin` file, or one for each section | Yes |

## Overview

A build tool turns a project into one *bundle*: the screens, their scripts, the
global script, and the assets. The board loads compiled screens from the
bundle. You edit screen files, or use Studio.

| Part | Who makes it |
|---|---|
| Bytecode of a script | The compiler (`rt/sc`) |
| Binary screens and the bundle | A writer library in C, which Studio links, so that the format lives in one place |
| The files that you add to your firmware | Studio, or the command-line tool |
| The loader | The runtime, on the board |

## The bundle

A bundle is **one file** by default, for example `ui.bin`: a header, a table,
and then the sections. You give the runtime one address, and no filesystem is
needed. All numbers are little-endian.

| Part | Contents |
|---|---|
| Header, 36 bytes | Magic `MUB1`, version 4 (`MUI_BUNDLE_VERSION`), section count, entry count, CRC, file size, and where each of the five sections starts |
| Table, 16 bytes each | Name hash, offset in its section, size, kind, section, 2 spare bytes. Sorted by hash, then kind. |
| Sections | Screens, scripts, fonts, images, data. Each starts on the alignment that you choose, at least 4 bytes. The CRC-32 of each data asset follows its bytes. |

```c
mui_bundle_t ui;
mui_asset_t file = MUI_ASSET_EXT(0);        /* or MUI_ASSET_MEM(pointer) */
if (mui_bundle_open(&ui, &file)) mui_rt_set_bundle(&ui);
```

In storage that isn't memory-mapped, the runtime reads the file through the
`mui_storage_t` driver that you give to `mui_storage_init()`: one read function.

The CRC covers the header after it and the table, not the data. Bytecode has
its own CRC, and fonts and images have one that `mui_asset_verify()` checks. A
compiled screen has no CRC: the loader checks every length and every read
against the size, so a damaged screen can show wrong values but can't read
outside its data. A reader refuses a bundle of any other version, and there is
no fallback.

The kinds are screen, script, font, image, and data. One name
can have one entry of each kind, as a screen and its script do. The device keeps no
names: it hashes the name that `navigate()` gets, and the build fails if two
entries have the same hash and kind. The loader searches the table with a small buffer, so
the table takes no RAM.

### Split into one file for each section

As an option, the writer gives the table and each section on its own, so that
you can put each in its own memory. You then fill the descriptor yourself, as
the generated code does:

```c
static const mui_bundle_t ui = {
    .table = MUI_ASSET_MEM(mui_table),
    .section = { MUI_ASSET_MEM(mui_screens), MUI_ASSET_MEM(mui_scripts),
                 MUI_ASSET_EXT(0x000000),    MUI_ASSET_EXT(0x040000) },
};
mui_rt_set_bundle(&ui);
```

### Board functions

The script image records the name and the types of every `board` function that
the scripts declare. `mui_sc_init()` refuses the image, with `MUI_SC_E_BOARD`, if
the firmware's table lacks one, or has it with other types. The guarantee is as
good as that table: a firmware that writes it by hand can give a wrong
signature, so make it with `mui_board_api` from the same `board.muis` as the
scripts. Events that the firmware raises are checked when the scripts compile,
and again at each call.

### Run the scripts

The bytecode is split, as the screens are. The script entry `main` holds what
stays in use: the root script, the names, and the tables. Each screen that has
code has its own script entry, named `@` and the screen's number, such as `@1`.
The tool that writes the bundle gets each part from `mui_sc_part()`. The
screen's entry holds the same number.

The engine loads a screen's part when the screen is shown. It uses a part in
memory where it is, and copies a part in external storage into one buffer, sized
for the largest screen. `main` holds a CRC-32 of each part, so the engine refuses
a part from another build.

```c
static uint32_t script_memory[1024];
mui_rt_sc_config_t scripts = {
    .memory = script_memory, .memory_size = sizeof script_memory,
    .boards = board_api_table, .board_count = BOARD_API_COUNT,
};
mui_rt_set_bundle(&ui);
if (mui_rt_sc_start(&ui, &scripts) == MUI_SC_E_BOARD) {
    /* The bundle is for other board functions: don't show it. */
}
mui_rt_navigate("home");
```

Your firmware decides what to do with a refused bundle. The runtime doesn't
unload it for you, and its screens still load without scripts.

## The two outputs

Both outputs include a `ui_bundle_data.h` with the descriptor above, the names of
the screens as constants, and `board_api.h`.

### C file

Each section is a `const` array with its own header. You choose where it goes
with a macro, which is empty unless you define it:

```c
#ifndef MUI_SCREENS_SECTION
#define MUI_SCREENS_SECTION
#endif
MUI_SCREENS_SECTION const uint8_t mui_screens[] = { /* ... */ };
```

Define it before you include the header, or with the compiler, for example
`-DMUI_SCREENS_SECTION=__attribute__((section(".extflash")))`. There is
nothing else to write.

### Binary files

The default is one `ui.bin`. If you split it, each section is a `.bin` file, the
`.h` file has the address and size of each, and the `.c` file has the
descriptor. You write the files to the flash, and you
provide the access:

| Memory | What you write |
|---|---|
| Memory-mapped | Nothing. Set the address. |
| SPI flash, SD card, and so on | The `mui_storage_t` driver that the library uses for assets today: `read_async`, and a call to `mui_storage_read_done()` |

No filesystem is needed. In both outputs, you also write the functions in
`board_api.h`, and the `load` and `save` hooks if a variable is `persist`.

## The compiled screen

A compiled screen is what the compiler resolves from the markup, so the board
reads it with no text parser. Every tag works, `<style>` rules and classes, and
scripts. Your own tags work after you describe them to the compiler with
`mui_bundle_set_tags()`.

```c
uint8_t *screen;
uint32_t size;
char why[96];
mui_bundle_compile_screen(text, strlen(text), &screen, &size, why);  /* on the host */
mui_bundle_item_t item = { "home", MUI_BUNDLE_SCREEN, MUI_SECTION_SCREENS, screen, size, 1 };
```

The writer is in `rt/tools/mui_screen_write.c`, and `rt/tools/mui_screen.c` is a
command-line tool for it. `mui_bundle_set_profile()` makes the compiler refuse
what a firmware leaves out; see
[Check screens and scripts against a firmware](RUNTIME_TARGET.md#check-screens-and-scripts-against-a-firmware).
`mui_rt_navigate()` loads a screen from the bundle. To
load one yourself, call `mui_rt_load_screen()`.

### The format

A compiled screen is a list of *operations*. The compiler resolves everything
that it can on the host: tag names become numbers, `<style>` rules and classes
become each element's own values, and colors, percentages, enums, and lists
become numbers. The board runs each operation with no parsing and no lookup by
name. All numbers are little-endian.

| Part | Contents |
|---|---|
| Header, 16 bytes | Magic `MUV2`; format 2; the needs, 3 bytes; the file size, 4 bytes; the window, 2 bytes: the most bytes from the start of an operation to the end of its last string, at most 288; the deepest nesting, 1 byte; 1 spare byte |
| Operations | 1 byte of code, 2 of length, and the data |

The *needs* are the `MUI_RT_NEED_*` bits of what the screen uses (see
[Runtime target](RUNTIME_TARGET.md)). The loader refuses a screen that needs a
feature that the firmware leaves out. The format byte only refuses a screen of
another format: the board has one loader, and no fallback.

| Code | Operation | Data |
|---|---|---|
| 1 | `NEW` | The tag number, then the tag's own arguments |
| 2 | `END` | None. It ends the newest element. |
| 3 | `RECT` | A mask: bits 0 to 3 say which of `x`, `y`, `w`, and `h` follow, and bits 4 to 7 mark each as a percentage. Then the values, 2 bytes each. |
| 4 | `FLAGS` | Bit 1 hides the element, and bit 2 disables it. |
| 5 | `TOUCH` | A `mui_touch_t` |
| 6 | `OPACITY` | 0 to 255 |
| 7 | `FONT` | The font's name, which the resolver finds |
| 8 | `ID` | The id |
| 9 | `HANDLERS` | Three names: `click`, `change`, and `submit`. `goto` and `back` become `@goto:page` and `@back`. |
| 10 | `PLACE` | A kind (`MUI_RT_PLACE_FLEX` or `MUI_RT_PLACE_GRID`), then the values of a flex item or a grid cell |
| 11 | `STYLE` | A mask of fields, then each field that it has: accent, panel, text, and surface colors; radius; border width; border color; shadow |
| 12 | `TEXT` | The text of a `<label>` or a `<button>`, after its children |

Each element is `NEW`, then its parts in the order of the table, then its
children, then `TEXT`, then `END`. Strings end with a zero byte. The tag numbers
are `MUI_RT_TAG_*` in `mui/mui_rt.h`. A firmware registers only the tags that it
uses, and a `NEW` with a number that isn't registered fails with
`MUI_RT_E_TAG` and the tag `#` and the number. Numbers from 128 are for your
own tags.

The loader allocates nothing. From memory that the processor maps, it reads the
operations in place. From external storage, it reads each operation through a
window of `MUI_RT_WINDOW` bytes (288) on the stack, so a screen never sits in
RAM whole. A tag's numbers and bytes stream past the window, and a list's rows
go straight from storage into the element's memory with `mui_rt_bytes()`. Each
string stays whole in the window: the compiler puts every string of an
operation in its first 288 bytes, and refuses an element whose strings are
longer. The frames of the nesting are on the stack too, `MUI_RT_DEPTH_MAX` (16)
of them. The loader refuses, with `MUI_RT_E_MEMORY`, a screen whose header asks
for a deeper nesting (tag `depth`) or, in external storage, a larger window
(tag `window`). It checks every length, the nesting, and every read of an
argument: a read past the end of an operation gives 0, or an empty string.

A list, such as the `items` of a `listbox`, is the count (2 bytes), the bytes
of its rows (2 bytes), and the rows, each with its zero.

A tag reads its arguments with `mui_rt_u8()`, `mui_rt_i16()`, `mui_rt_u32()`,
and `mui_rt_str()`, and copies bytes with `mui_rt_bytes()`, in the order that
the compiler writes them. A string from `mui_rt_str()` is valid only during
the tag's hook, until the tag reads past it. The compiler
(`tag_args()` in `rt/tools/mui_screen_write.c`) and each tag's `create` hook
are the two halves of one format, so change both together, and bump
`MUI_BUNDLE_VERSION` and the format byte.

The attribute schema (`rt/src/mui_rt_schema.c`, `mui/mui_rt_schema.h`) and the
markup parser (`rt/src/mui_xml.c`) are for the computer: Studio, the compiler,
and the tools use them, and a firmware doesn't link them. The schema lists every
tag and attribute, with its type, range, and default.

An earlier version stored each attribute as text and parsed it on the board.
That moved about 4 KB of flash into the loader for parsing, rules, and names.
For why the board now takes resolved values, and what it measured, see
[A smaller screen loader](LOADER_STUDY.md).

## Script memory

The loader of screens keeps nothing, but bytecode in external storage is
different. The VM runs code from
memory that the CPU can address. The compiled image is therefore split: a first
part with the tables and the root script's code, and then the code of each
screen. For storage that isn't memory-mapped, you keep the first part in RAM
(`mui_sc_resident_size()`), and `mui_sc_enter()` reads the current screen's code
into a buffer of `mui_sc_code_buffer_size()` bytes through your `read` hook. For
an image that is whole in memory, nothing is copied. The variables of every
screen stay in RAM in both cases. The VM does this today.

## Script scopes

A project has one *root script*, and each screen can have several scripts. The
scripts of a screen share one scope, and compile in the order of the script
tree. The compiler and the VM do this today (`screen` in `mui_sc_source_t`, and
`mui_sc_enter()`).

| | Lives | Who sees it |
|---|---|---|
| Variable in the root script, with or without `static` | As long as the VM | The root script and every screen |
| `int x` at the top of a screen script | Starts again each time the screen loads | That screen |
| `static int x` in a screen script | As long as the VM | That screen |
| `persist` anywhere | Across power-off | As its scope |

- `static` in the root script has no effect, and the compiler gives a warning.
- A screen sees the functions and variables of the root script, and nothing of
  another screen. A screen's variable hides a root variable of the same name,
  with a warning.
- The root script sees no screen, and no element of a screen.
- When the root script and the current screen have a function of one name, as
  for an event, both run, the root's first.
- A page change stops every timer, including the timers that the root script
  starts.

**How the memory is arranged:** one block holds the variables of the root
script and of every screen, and then the local variables of the functions that
run. All screens' variables take RAM all the time.

## Effects

- A board never parses markup, so `mui_xml.c` is for the PC tools only.
- `mui_rt_set_pages()` returns compiled screens that you keep yourself. A bundle
  uses `mui_rt_set_bundle()`.
- A template that a script adds is a compiled screen with one element, stored in
  the bundle as `MUI_BUNDLE_TEMPLATE`. A firmware without a bundle gives its
  templates to `mui_rt_set_templates()`. A copy's `id` is `#` and a number, and
  its parts are `#<number>.<id>`, so ids never clash.
- The C export keeps working from the same screen files.
- Compression of compiled screens isn't planned.

## Stages

1. The bundle table and the writer library, and `mui_rt_set_bundle()`. Built.
2. The compiled screen and its loader. Built.
3. Elements and handlers in the compiler and the VM. Built.
4. Global and screen scopes. Built.
5. The two outputs in Studio.

## Open questions

1. **Scope rules.** Are the rules above right? In particular, a `static` in a
   screen keeps its value, so all screens' `static` variables take RAM all the
   time.
2. **Bytecode in external storage.** Is copying the current screen's script into
   RAM acceptable?
3. **Events that both define.** Both run, global first.

The second and third questions have working answers, which are in the text
above: the script of the current screen is copied into RAM, and the global
function runs first.
