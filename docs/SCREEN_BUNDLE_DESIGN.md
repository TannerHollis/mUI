# Compiled screens, the bundle, and script scopes

**Status: the bundle table is built, and the rest is a design.** For the
language, see [A typed script language and a screen bundle](SCRIPT_LANGUAGE_DESIGN.md).

Built: the writer (`rt/tools/mui_bundle_write.c`), the reader
(`mui_bundle_check()` and `mui_bundle_find()` in `mui/mui_bundle.h`),
`mui_rt_set_bundle()`, which makes `mui_rt_navigate()` load screens from the
bundle, in memory or in external storage, and the compiled screen. A screen in a
bundle is compiled, or XML text, plain or packed.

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
| Header, 36 bytes | Magic `MUB1`, version 3, section count, entry count, CRC, file size, and where each of the five sections starts |
| Table, 16 bytes each | Name hash, offset in its section, size, kind, section, 2 spare bytes. Sorted by hash, then kind. |
| Sections | Screens, scripts, fonts, images, data. Each starts on the alignment that you choose, at least 4 bytes. The CRC-32 of each data asset follows its bytes. |

```c
mui_bundle_t ui;
mui_asset_t file = MUI_ASSET_EXT(0);        /* or MUI_ASSET_MEM(pointer) */
if (mui_bundle_open(&ui, &file)) mui_rt_set_bundle(&ui);
```

In storage that isn't memory-mapped, the runtime reads the file through the
`mui_storage_t` driver that you give to `mui_storage_init()`: one read function.

The CRC covers the header after it and the table, not the data. Screens in XML
have no check of their own, packed ones and bytecode do, and fonts and images
have one that `mui_asset_verify()` checks.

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
screen's XML entry holds the same number.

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
unload it for you, and its XML screens still load without scripts.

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

A compiled screen is what the XML parser reports, saved as records, so the
board reads it with no parser. Every tag works as it does with XML, including
your own tags, `<style>` rules, and scripts.

```c
uint8_t *screen;
uint32_t size;
char why[96];
mui_bundle_compile_screen(xml, strlen(xml), &screen, &size, why);  /* on the host */
mui_bundle_item_t item = { "home", MUI_BUNDLE_SCREEN, MUI_SECTION_SCREENS, screen, size, 1 };
```

The writer is in `rt/tools/mui_screen_write.c`. When a name has both a compiled
entry and an XML entry, `mui_rt_navigate()` loads the compiled one. To load one
yourself, call `mui_rt_load_screen()`.

| Part | Contents |
|---|---|
| Header, 16 bytes | Magic `MUV1`, version 1, 3 spare bytes, file size, CRC of the records |
| Records | 1 byte of kind, 2 of length, and the data |

| Record | Data |
|---|---|
| 1, element start | Attribute count, the tag, then each name and value. Strings end with a zero byte. |
| 2, text | Text, in pieces of up to 64 bytes |
| 3, element end | None |

The loader reads one record at a time into a buffer on the stack, so a screen
never sits in RAM whole. It checks every length, the nesting depth, and the
attribute count, and it checks the CRC before any script runs. It takes the
limits of the parser (`MUI_XML_BUF_MAX`, `MUI_XML_ATTR_MAX`, and
`MUI_XML_DEPTH_MAX`), so build the writer and the firmware with the same values.

Attribute values stay text: the board still reads `"#336699"` and `"50%"`. An
earlier draft of this design stored numbers and colors instead. That needs a
second way to create each widget, which costs much more flash than it saves.

### XML loading

`MUI_RT_XML` is 1 by default. Set it to 0 for firmware that loads only compiled
screens. The parser and everything that takes XML text then don't exist:
`mui_rt_load()`, `mui_rt_feed()`, `mui_rt_load_asset()`, `mui_rt_load_packed()`,
`mui_rt_append()`, and `mui_rt_set_pages()`. In TinyScript, `append` and templates
fail. `MUI_RT_BINARY`, which is 1 by default, is the loader of compiled screens.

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

- Screens made at run time from XML text need `MUI_RT_XML` set to 1.
- `mui_rt_set_pages()` stays for XML. A bundle uses `mui_rt_set_bundle()`.
- Templates that a script adds (`list->add(row)`) need compiled templates in
  the screen. This isn't designed yet.
- The C export keeps working from the same XML.
- The packed XML format stays for XML builds. Compression of compiled screens
  isn't planned.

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
