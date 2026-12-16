# Compiled screens, the bundle, and script scopes

**Status: the bundle table is built, and the rest is a design.** For the
language, see [A typed script language and a screen bundle](SCRIPT_LANGUAGE_DESIGN.md).

Built: the writer (`rt/tools/mg_bundle_write.c`), the reader
(`mg_bundle_check()` and `mg_bundle_find()` in `mgui/mg_bundle.h`), and
`mg_rt_set_bundle()`, which makes `mg_rt_navigate()` load screens from the
bundle, in memory or in external storage. Until the binary screen exists, a
screen in a bundle is XML text, plain or packed.

A project has three outputs:

| Output | Runtime on the board |
|---|---|
| Plain C, for a static UI | None |
| Embedded bundle: `const` arrays in C | Yes |
| Binary bundle: one `.bin` file, or one for each section | Yes |

## Overview

A build tool turns a project into one *bundle*: the screens, their scripts, the
global script, and the assets. The board loads screens from the bundle and
parses no XML. You still edit XML, or use Studio.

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
| Header, 32 bytes | Magic `MGB1`, version 2, section count, entry count, CRC, file size, and where each of the four sections starts |
| Table, 16 bytes each | Name hash, offset in its section, size, kind, section, 2 spare bytes. Sorted by hash, then kind. |
| Sections | Screens, scripts, fonts, images. Each starts on the alignment that you choose, at least 4 bytes. |

```c
mg_bundle_t ui;
mg_asset_t file = MG_ASSET_EXT(0);          /* or MG_ASSET_MEM(pointer) */
if (mg_bundle_open(&ui, &file)) mg_rt_set_bundle(&ui);
```

In storage that isn't memory-mapped, the runtime reads the file through the
`mg_storage_t` driver that you give to `mg_storage_init()`: one read function.

The CRC covers the header after it and the table, not the data. Screens in XML
have no check of their own, packed ones and bytecode do, and fonts and images
have one that `mg_asset_verify()` checks.

The kinds are XML screen, binary screen, script, font, image, and data. One name
can have one entry of each kind, as a screen and its script do. The device keeps no
names: it hashes the name that `navigate()` gets, and the build fails if two
entries have the same hash and kind. The loader searches the table with a small buffer, so
the table takes no RAM.

### Split into one file for each section

As an option, the writer gives the table and each section on its own, so that
you can put each in its own memory. You then fill the descriptor yourself, as
the generated code does:

```c
static const mg_bundle_t ui = {
    .table = MG_ASSET_MEM(mgui_table),
    .section = { MG_ASSET_MEM(mgui_screens), MG_ASSET_MEM(mgui_scripts),
                 MG_ASSET_EXT(0x000000),     MG_ASSET_EXT(0x040000) },
};
mg_rt_set_bundle(&ui);
```

### Board functions

The script image records the name and the types of every `board` function that
the scripts declare. `mg_sc_init()` refuses the image, with `MG_SC_E_BOARD`, if
the firmware's table lacks one, or has it with other types. The guarantee is as
good as that table: a firmware that writes it by hand can give a wrong
signature, so make it with `mg_board_api` from the same `board.mgs` as the
scripts. Events that the firmware raises are checked when the scripts compile,
and again at each call.

### Run the scripts

The bytecode of all scripts is one entry, `main`, of the kind script. Each
screen's XML entry holds the screen's number, the one that its scripts had when
they compiled.

```c
static uint32_t script_memory[1024];
mg_rt_sc_config_t scripts = {
    .memory = script_memory, .memory_size = sizeof script_memory,
    .boards = board_api_table, .board_count = BOARD_API_COUNT,
};
mg_rt_set_bundle(&ui);
if (mg_rt_sc_start(&ui, &scripts) == MG_SC_E_BOARD) {
    /* The bundle is for other board functions: don't show it. */
}
mg_rt_navigate("home");
```

Your firmware decides what to do with a refused bundle. The runtime doesn't
unload it for you, and its XML screens still load without scripts.

## The two outputs

Both outputs include a `mgui_bundle.h` with the descriptor above, the names of
the screens as constants, and `board_api.h`.

### C file

Each section is a `const` array with its own header. You choose where it goes
with a macro, which is empty unless you define it:

```c
#ifndef MGUI_SCREENS_SECTION
#define MGUI_SCREENS_SECTION
#endif
MGUI_SCREENS_SECTION const uint8_t mgui_screens[] = { /* ... */ };
```

Define it before you include the header, or with the compiler, for example
`-DMGUI_SCREENS_SECTION=__attribute__((section(".extflash")))`. There is
nothing else to write.

### Binary files

The default is one `ui.bin`. If you split it, each section is a `.bin` file, the
`.h` file has the address and size of each, and the `.c` file has the
descriptor. You write the files to the flash, and you
provide the access:

| Memory | What you write |
|---|---|
| Memory-mapped | Nothing. Set the address. |
| SPI flash, SD card, and so on | The `mg_storage_t` driver that the library uses for assets today: `read_async`, and a call to `mg_storage_read_done()` |

No filesystem is needed. In both outputs, you also write the functions in
`board_api.h`, and the `load` and `save` hooks if a variable is `persist`.

## The binary screen

A screen is a header, then element records in document order, then the styles
and the strings.

```
header    element count, style count, id count, offsets, CRC
element   u8 type, u8 depth, u16 length, then properties: u8 key, value
style     u8 length, then properties of a style
strings   each ends with a zero byte
```

- **Types and keys** are stable numbers, made from the schema table. A key has
  one value type. A loader skips a key that it doesn't know, so a newer tool
  can add one.
- **Values** are what the runtime would parse: numbers, RGB colors, percent
  flags, and offsets of strings. Nothing is parsed on the board.
- **Classes and `<style>` rules** are applied when the tool builds. Equal
  styles are stored once.
- **Fonts and images** are names that your resolver gets, as today. Later they
  can be bundle entries.
- **Elements and scripts** meet by index. The compiler gets the list of ids and
  their tags, and each id becomes a number. The loader keeps one pointer for
  each element that has an id.
- **Handlers** are an element index, an event, and a function number. `goto`
  and `back` are built in, without a function.

The loader reads one record at a time into a small buffer, creates the widget,
and moves on, so a screen never sits in RAM whole.

**Bytecode in external storage** is the exception. The VM runs code from
memory that the CPU can address. The compiled image is therefore split: a first
part with the tables and the root script's code, and then the code of each
screen. For storage that isn't memory-mapped, you keep the first part in RAM
(`mg_sc_resident_size()`), and `mg_sc_enter()` reads the current screen's code
into a buffer of `mg_sc_code_buffer_size()` bytes through your `read` hook. For
an image that is whole in memory, nothing is copied. The variables of every
screen stay in RAM in both cases. The VM does this today.

### XML loading

A switch, `MG_RT_XML`, keeps the XML parser. It is 1 by default for firmware
that loads text, and 0 in the bundle builds. With it off, `mg_rt_load()` and
the streaming functions don't exist.

## Script scopes

A project has one *root script*, and each screen can have several scripts. The
scripts of a screen share one scope, and compile in the order of the script
tree. The compiler and the VM do this today (`screen` in `mg_sc_source_t`, and
`mg_sc_enter()`).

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
- A screen's timers stop when it unloads. Timers that the root script starts
  keep running. (Timers aren't built yet.)

**How the memory is arranged:** one block holds the variables of the root
script and of every screen, and then the local variables of the functions that
run. All screens' variables take RAM all the time.

## Effects

- Screens made at run time from XML text need `MG_RT_XML` set to 1.
- `mg_rt_set_pages()` stays for XML. A bundle uses `mg_rt_set_bundle()`.
- Templates that a script adds (`list->add(row)`) need compiled templates in
  the screen. This isn't designed yet.
- The C export keeps working from the same XML.
- The packed XML format stays for XML builds. Compression of binary screens
  isn't planned.

## Stages

1. The bundle table and the writer library, and `mg_rt_set_bundle()`.
2. The binary screen and its loader, for the tags that have no special
   children, then for the rest.
3. Elements and handlers in the compiler and the VM.
4. Global and screen scopes.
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
