# Screens and bundles

A screen starts as an XML file on your PC. Before the device shows it, the screen can take one of
three forms: plain XML text, packed XML text, or a compiled screen. A bundle then collects the
screens, scripts, fonts, and images of a project in one file that the runtime searches by name.

This chapter follows a screen through each form, and explains what each form costs in flash, in
RAM, and in code. The form that you choose decides which parts of the runtime your firmware links.

> **In this chapter:** You learn the following:
>
> - What a plain document, a packed document, and a compiled screen are, and what each one costs.
> - How a bundle is laid out, written, opened, split, and placed in memory.
> - How the runtime changes pages, and what happens to a page that fails to load.
> - Which variables a global script and a screen script share, and where script memory comes from.
> - Which parts of the bundle design are built, and which are not.

## The forms of a screen

A screen has one source, which is XML, and three stored forms. The following figure shows the
three forms and the function that loads each one.

![One XML file becomes a plain document, a packed document, or a compiled screen, and each form has its own loader](figures/09-screen-forms.svg "The forms of one screen, with the sizes of the worked example")

The following table compares the three forms.

| Form | What is stored | Loader | Switch | Needs the XML parser |
|---|---|---|---|---|
| Plain document | The XML text | `mui_rt_load()`, `mui_rt_feed()`, `mui_rt_load_asset()` | `MUI_RT_XML` | Yes |
| Packed document | The XML text, compressed with LZSS | `mui_rt_load_packed()` | `MUI_RT_PACKED` | Yes |
| Compiled screen | Records of what the parser reports | `mui_rt_load_screen()` | `MUI_RT_BINARY` | No |

All three switches are in `rt/include/mui/mui_rt.h`, and all three are 1 by default. The linker
drops a loader that your firmware never calls, if you link with section garbage collection.

> **Key idea:** Every form produces the same widgets. The loaders differ only in how the elements
> reach the tag functions. `tests/test_rt_screen.c` loads the same screen as XML and as a compiled
> screen and compares the two widget trees, and `tests/test_rt_theme.c` checks one attribute in
> all the forms, including a page of a bundle.

## Plain documents

A plain document is the XML file, byte for byte. [Runtime documents](07-runtime-documents.md)
describes the tags and the loaders. This chapter needs only two facts about them:

- `mui_rt_load()` takes text that is in memory. `mui_rt_load_asset()` takes an `mui_asset_t`, so the
  text can be in external storage, and the function reads it in pieces that fit in a small buffer.
- The parser works on a stream. The whole document is never in RAM, wherever it is stored.

## Packed documents

A packed document is a plain document that a tool compressed. The goal is space. The format doesn't
hide the content.

The method is LZSS with a window of up to 1 KB. The decoder is small, and it works on a stream, so
a document in external storage still never sits in RAM whole. `mui_rt_load_packed()` reads 32 bytes
at a time, decodes them, and gives each piece to the same parser that reads a plain document.

The following table lists what packing saves and what it costs. The numbers come from
[Compressed documents](../COMPRESSED_DOCUMENTS.md), which has the measurements and the format.

| | Value |
|---|---|
| Size of a packed document | 0.58 to 0.70 of the original for documents of 0.7 to 1.5 KB |
| Flash for the loader | 1,016 bytes on Cortex-M0+ (GCC 13.3, `-Os`) |
| RAM while a document loads | A window of `2^window` bytes from the heap, which is 1 KB by default |
| Static RAM | None |
| Break-even point | About 2.9 KB of documents |

The loader takes the window with `mui_malloc()` and gives it back before the function returns.
The size check `size_ts_packed_m0` in `tests/CMakeLists.txt` links the loader into a test firmware
and fails if the firmware grows past its budget of 46,200 bytes.

A packed document starts with the two bytes `MZ`. A document that doesn't start with them loads as
plain XML, so one call to `mui_rt_load_packed()` reads both kinds. The 9-byte header also holds a
CRC-16 of the original text. If the header, the body, or the checksum is wrong, the function
discards the partial document, returns `NULL`, and sets the status to `MUI_RT_E_READ`.

The following snippet packs a document on the PC. The encoder is `rt/tools/mui_rt_pack.c`, and it
needs only the C library.

```c
#include "mui_rt_pack.h"

size_t cap = mui_rt_pack_bound(size);                /* the buffer size */
uint8_t *out = malloc(cap);
size_t n = mui_rt_pack(doc, size, out, 10);          /* a window of 1 KB */
```

The last argument is the base-2 logarithm of the window, from 8 to 12. A device refuses a document
whose window is larger than `MUI_RT_PACKED_WINDOW`, which is 10 by default. If packing doesn't
make a document smaller, `mui_rt_pack()` stores it uncompressed, with the header and the checksum.

> **Limitation:** A small document can grow. The header is 9 bytes, and a short text repeats
> little. Pack documents only when the total is well above the break-even point. mUI Studio
> warns you when packing saves less than the loader costs.

## Compiled screens

A compiled screen is what the XML parser reports, saved as records. The device reads the records
and calls the same tag functions, so it needs no parser. `mui_bundle_compile_screen()` in
`rt/tools/mui_screen_write.c` writes a compiled screen on the PC, and `mui_rt_load_screen()` in
`rt/src/mui_rt.c` loads it on the device.

The following table shows the layout. All numbers are little-endian.

| Part | Contents |
|---|---|
| Header, 16 bytes | The magic `MUV1`, the version 1, 3 spare bytes, the file size, and a CRC-32 of the records |
| Record | 1 byte of kind, 2 bytes of length, and the data |

There are three kinds of record, which the following table lists.

| Kind | Meaning | Data |
|---|---|---|
| 1 | Element start | The attribute count, the tag, and then each attribute name and value. Each string ends with a zero byte. |
| 2 | Text | Text, in pieces of up to `MUI_XML_TEXT_MAX` bytes, which is 64 by default |
| 3 | Element end | None |

Keep the following properties in mind:

- **Attribute values stay text.** The device still reads `"#336699"` and `"50%"`. A compiled screen
  saves the parser, not the conversion of values.
- **Everything in the XML survives, except what the parser drops.** Comments, the XML declaration,
  and text that is only white space are not stored. Your own tags, `<style>` rules, and
  `<script>` elements are stored like any other element.
- **The loader keeps nothing whole.** It reads one record at a time into a buffer on the stack of
  `MUI_XML_BUF_MAX + 1` bytes, which is 385 by default.
- **The loader checks the data.** It checks every length, the nesting depth against
  `MUI_XML_DEPTH_MAX`, and the attribute count against `MUI_XML_ATTR_MAX`. It checks the CRC before
  any script runs. Damaged data gives `MUI_RT_E_READ`, and the partial screen is discarded.
- **A wrong screen fails in the same way.** An unknown tag or a bad attribute value gives the same
  error from a compiled screen as from the XML.

> **Important:** The writer uses the limits of the parser. Build the tool that compiles your
> screens and your firmware with the same `MUI_XML_BUF_MAX`, `MUI_XML_ATTR_MAX`, and
> `MUI_XML_DEPTH_MAX`. mUI Studio compiles with the defaults, so don't set lower limits on the
> board.

### Leave out the XML parser

To build firmware that loads only compiled screens, set `MUI_RT_XML` to 0. The parser and every
function that takes XML text then don't exist: `mui_rt_load()`, `mui_rt_feed()`,
`mui_rt_load_asset()`, `mui_rt_load_packed()`, `mui_rt_append()`, `mui_rt_append_to()`, and
`mui_rt_set_pages()`. `MUI_RT_PACKED` becomes 0 too, because a packed document is XML text.

The test `rt_screen_noxml` builds the runtime with `MUI_RT_XML=0` and runs `tests/test_rt_screen.c`
against it. mUI Studio's test `bundle_run_xml0` does the same for a bundle with scripts.

> **Limitation:** With `MUI_RT_XML` set to 0, a script can't add elements from XML text. In the
> typed script language, a call that appends XML stops the script with an error. This guide
> can't give the flash that the parser takes, because the repository has no size check for a
> firmware without it.

### Worked example: one screen in each form

The screen is `studio/tests/muis/main.xml`: three buttons, a label, a slider, and a script of 8
lines. It has 661 bytes. The following listing shows its first lines.

```xml
<mui>
  <button id="go" x="10" y="10" w="80" h="30" text="Go" onclick="pressed"/>
  <button id="next" x="100" y="10" w="80" h="30" text="Next" goto="second"/>
```

The following table follows the screen, and the one-button screen `plain.xml` next to it, through
each form.

| Form | `main.xml` | `plain.xml` | Where the number comes from |
|---|---|---|---|
| Plain document | 661 bytes | 92 bytes | The files |
| Packed document, 1 KB window | 410 bytes | 99 bytes | The algorithm of `mui_rt_pack()`, run on the files for this guide |
| Compiled screen | 609 bytes | 94 bytes | The entry sizes in the bundle that Studio builds from `studio/tests/muis` |

The table shows three things:

- Packing brings the larger screen to 62% of its size. That agrees with the 0.58 to 0.70 that the
  reference page measured on other documents.
- The one-button screen grows in both forms. A packed document adds a 9-byte header, and a
  compiled screen adds a 16-byte header and 3 bytes for each record.
- A compiled screen is not a compressed screen. `main.xml` shrinks by 8%, mostly because white
  space, quotes, and angle brackets go away. The saving of a compiled screen is the parser, not
  the data.

You can check the 94 bytes of `plain.xml` by hand. The screen is one `<mui>` with one `<button>`
that has seven attributes:

| Record | Bytes |
|---|---|
| Header | 16 |
| Start of `mui`: 3, the count, and `mui` with its zero | 8 |
| Start of `button`: 3, the count, `button`, and 7 names and 7 values, each with its zero | 64 |
| End of `button` | 3 |
| End of `mui` | 3 |
| Total | 94 |

## The bundle

A bundle holds the screens of a project, their scripts, and other assets. The runtime finds each
entry by name. A bundle needs no filesystem: you give the runtime one address, in memory or in
external storage. The header is `rt/include/mui/mui_bundle.h`, the reader is
`rt/src/mui_rt_bundle.c`, and the writer is `rt/tools/mui_bundle_write.c`.

The following figure shows a bundle in one file and the same bundle split into one file for each
section.

![A bundle is a header, a table, and five sections, and a split bundle has one file for each](figures/09-bundle-layout.svg "The layout of a bundle, in one file and split")

The following table lists the parts. All numbers are little-endian.

| Part | Contents |
|---|---|
| Header, 36 bytes | The magic `MUB1`, the version 3, the section count, the entry count, a CRC-32, the file size, and the offset of each of the five sections |
| Table, 16 bytes for each entry | The hash of the name, the offset in its section, the size, the kind, the section, and the screen number |
| Sections | Screens, scripts, fonts, images, and data, in this order. The CRC-32 of each data asset follows its bytes. |

An entry has one of six kinds: `MUI_BUNDLE_XML` (a screen as XML text, plain or packed),
`MUI_BUNDLE_SCREEN` (a compiled screen), `MUI_BUNDLE_SCRIPT`, `MUI_BUNDLE_FONT`, `MUI_BUNDLE_IMAGE`,
and `MUI_BUNDLE_DATA`. One name can have one entry of each kind.

Keep the following properties in mind:

- **The device keeps no names.** The table stores a 32-bit FNV-1a hash of each name. The table is
  sorted by hash and then by kind, and `mui_bundle_find()` searches it with a binary search.
- **The table takes no RAM.** The reader keeps no copy. It reads one 16-byte entry at a time.
- **The CRC covers the table, not the data.** It covers the header after the CRC field and all
  entries. A compiled screen and a packed document have a check of their own, and
  `mui_asset_verify()` checks a font or an image. `mui_rt_asset_verify()` checks a data asset against
  the CRC-32 that follows it. A screen that is plain XML text has no check.
- **Two names can't share a hash and a kind.** `mui_bundle_write()` refuses them and asks you to
  rename one.

### Write a bundle

`mui_bundle_write()` runs on the PC. You give it a list of items, and it lays them out. The
following snippet, adapted from `tests/test_rt_screen.c`, compiles a screen and writes a bundle
with one entry.

```c
uint8_t *h;
uint32_t hs;
char why[96];
mui_bundle_compile_screen(home, sizeof home - 1, &h, &hs, why);

const mui_bundle_item_t items[] = {
    { "home", MUI_BUNDLE_SCREEN, MUI_SECTION_SCREENS, h, hs, 1 },
};
mui_bundle_image_t img;
mui_bundle_write(items, 1, NULL, &img);     /* NULL: every section starts on a multiple of 4 */
/* img.file and img.file_size are the bundle. Free it with mui_bundle_free(&img). */
```

The last field of an item is the screen number that the scripts of that screen had when they
compiled, or 0 for a screen with no script. [Script scopes](#script-scopes) explains the number.

The writer applies these layout rules:

- Each item starts on a multiple of 4 bytes in its section.
- Each section starts on a multiple of its alignment in the file. The third argument is an array
  of four alignments. Each one is a power of 2 from 4 bytes to 1 MB, and 0 means 4.
- An empty section has no data and an offset of 0.
- A bundle holds at most 65,535 entries.

In mUI Studio, you don't call the writer. **Project > Build Bundle** (Shift+F7) calls it for
you. Studio stores every screen in compiled form, compiles the typed scripts into one entry,
bakes the fonts and images, and takes the alignment of each section from the memories of the
project. [The three outputs](10-three-outputs.md) lists the files that Studio writes.

### Open a bundle on the device

For a bundle in one file, call `mui_bundle_open()` with the place where the file starts. Then give
the bundle to the runtime with `mui_rt_set_bundle()`. The following snippet shows both calls.

```c
static mui_bundle_t ui;                     /* must stay valid */
mui_asset_t file = MUI_ASSET_EXT(0);        /* or MUI_ASSET_MEM(pointer) */
if (mui_bundle_open(&ui, &file) && mui_rt_set_bundle(&ui)) mui_rt_navigate("home");
```

`mui_bundle_open()` reads the header, checks that each section lies inside the file, fills the
`mui_bundle_t` descriptor, and checks the CRC of the table. `mui_rt_set_bundle()` checks the CRC
again and makes `mui_rt_navigate()` load screens from the bundle. Pass `NULL` to remove the bundle.

For external storage, call `mui_storage_init()` with your driver first. The bundle functions read
through that driver and wait for each read, so call them from the main loop.
[Port mUI to your board](12-porting.md) describes the driver.

To get an entry yourself, call `mui_bundle_find()`. It gives you an `mui_asset_t` and a size:

```c
mui_asset_t font;
uint32_t size;
if (mui_bundle_find(&ui, "ui_font", MUI_BUNDLE_FONT, &font, &size)) { /* ... */ }
```

> **Limitation:** The runtime doesn't look up fonts and images in the bundle by itself. A document
> names a font or an image, and the runtime asks the resolver that you set with
> `mui_rt_set_resolver()`. Your resolver gets the asset with `mui_bundle_find()`.

### Split a bundle into one file for each section

`mui_bundle_write()` also gives the table and each section on their own, in `table` and
`section[]` of the `mui_bundle_image_t`. You can then put each part in a different memory. For
example, the table and the screens go in internal flash, and the fonts and images go in SPI
flash.

A split bundle has no single file to open, so you write the descriptor yourself. The following
descriptor is adapted from the `bin/ui_bundle.c` that Studio wrote for the split bundle of its test
project, with comments added. Every part is in an external memory named `qspi`.

```c
const mui_bundle_t mui_ui = {
    MUI_ASSET_EXT(0x90000000u),             /* the header and the table */
    {
        MUI_ASSET_EXT(0x90001000u),         /* screens */
        MUI_ASSET_EXT(0),                   /* scripts: this project has none */
        MUI_ASSET_EXT(0x90004000u),         /* fonts */
        MUI_ASSET_EXT(0x90009000u),         /* images */
        MUI_ASSET_EXT(0),                   /* data: this project has none */
    },
};
```

Give the descriptor to `mui_rt_set_bundle()` directly. Don't call `mui_bundle_open()` for a split
bundle: the header of a split table holds no section offsets.

### Place a bundle in memory

A bundle can live in three kinds of place. The following table shows what you write for each.

| Where the bundle is | How you name it | What you provide |
|---|---|---|
| A `const` array in the firmware | `MUI_ASSET_MEM(array)` | Nothing |
| Memory-mapped flash, programmed from a `.bin` file | `MUI_ASSET_MEM((const uint8_t *)address)` | Nothing |
| Storage that the CPU can't address, such as SPI flash | `MUI_ASSET_EXT(address)` | An `mui_storage_t` driver with a `read_async` function |

Studio writes the bundle in two ways on every build, and you use one of them:

- **`.bin` files** in `bundle/bin`, with a header `ui_bundle.h` that has the address and size of
  each file. You program the files into flash.
- **C arrays** in `bundle/c/ui_bundle_data.c`. Each array has a macro that is empty unless you define
  it, so you can place the array with your linker.

The following lines show how the C file declares one array. The union makes the array start on a
multiple of 4 bytes.

```c
#ifndef MUI_SCREENS_SECTION
#define MUI_SCREENS_SECTION
#endif
MUI_SCREENS_SECTION static const union {
    uint8_t bytes[1377];
    uint32_t align;
} mui_screens = { { /* ... */ } };
```

To place that array, define the macro when you compile the file, for example with
`-DMUI_SCREENS_SECTION=__attribute__((section(".extflash")))`.

> **Note:** Studio places a bundle at the base address of its memory. Don't also program the
> `.bin` file that **Build Resources** (F7) writes for the same memory.

## Pages and navigation

A page is a named screen that the runtime can switch to. The code is `rt/src/mui_rt_nav.c`, and the
switch `MUI_RT_PAGES` turns it on, which is the default.

The runtime gets a page from one of two sources:

- A bundle, which you set with `mui_rt_set_bundle()`. The runtime looks here first. If a name has
  both a compiled entry and an XML entry, the runtime loads the compiled one.
- A function that returns XML text for a name, which you set with `mui_rt_set_pages()`. The
  runtime asks it for a name that the bundle doesn't have. It exists only when `MUI_RT_XML` is 1.

The following table lists the functions.

| Function | What it does |
|---|---|
| `mui_rt_navigate(name)` | Asks to show a page. Returns false if there is no page source, or if the name is empty or too long. |
| `mui_rt_back()` | Asks to return to the previous page. Returns false if there is none. |
| `mui_rt_poll()` | Applies a pending change now. `mui_rt_tick()` calls it for you. |
| `mui_rt_page()` | Returns the document of the page that shows now, or `NULL`. |
| `mui_rt_set_page_parent(obj)` | Sets the object that pages load into. The default is `mui_screen()`. |

`mui_rt_navigate()` only records the request. The change happens in the next `mui_rt_tick()`, so an
event handler or a script can ask to leave its own page. The following lines, adapted from
`tests/test_bundle.c`, show the pattern.

```c
mui_rt_set_bundle(&ui);
mui_rt_navigate("home");
mui_rt_poll();                              /* or the next mui_rt_tick() */
mui_obj_t *go = mui_rt_find(mui_rt_page(), "go");
```

When the runtime applies a change, it does these steps in order:

1. It asks the sources whether the page exists. If no source has it, nothing changes, and the log
   says "no such page".
2. It stops every script timer and resets the script engine.
3. It loads the new page.
4. It unloads the old page, and puts the old name on the back stack.

Keep these rules in mind:

- **Two pages exist for a moment.** The new page loads before the old one unloads, so the heap
  must hold both.
- **A page that fails to load doesn't replace the old one.** The old page's scripts were already
  reset, so the runtime loads the old page again and then removes the first copy.
- **The back stack is short.** It holds `MUI_RT_NAV_DEPTH` names, which is 4 by default. When it is
  full, the runtime forgets the oldest name.
- **A page name is short.** `MUI_RT_PAGE_NAME` is 24 bytes with the final zero, so a name has at
  most 23 bytes.
- **A button can change the page with no script.** Write `<button goto="settings">` or
  `<button back>`.

`mui_rt_navigate()` returns true for a name that no source has, because it doesn't look the page
up until the next tick. Read `mui_rt_page()` after the tick to see what shows.

## Script scopes

A bundle runs scripts in the typed script language, which [The script
language](08-script-language.md) describes. A host tool compiles all the scripts of a project
together and splits the bytecode by screen with `mui_sc_part()`. Each part is a bundle entry of the kind
`MUI_BUNDLE_SCRIPT`:

- **`main`** holds what stays in use: the global script, the names, and the tables. It also holds a
  CRC-32 of each screen's part, so the engine refuses a part from another build.
- **`@` and a screen's number**, such as `@1`, holds the code of one screen.

The engine loads a screen's part when the screen shows. It uses a part in memory where it is, and
copies a part in external storage into one buffer, sized for the largest screen.

A project has two levels of script:

- **The global script.** One file, `global.muis`, that every screen shares. The code and some
  documents call it the root script.
- **Screen scripts.** The `<script type="muis">` elements of a screen. A screen can have several,
  and they share one scope.

Each screen that has a script gets a number from 1 to 255 when the scripts compile. The table
entry of the screen stores that number, and `mui_bundle_screen()` reads it. When a page shows, the
engine calls `mui_sc_enter()` with the number, which makes that screen's functions and variables
the current ones, and loads the screen's part. In the test project, `main` is 1, `second` is 2, and `plain`, which has no
script of its own, is 0.

The following table says how long each variable lives and who sees it.

| Declaration | Lives | Who sees it |
|---|---|---|
| A variable in the global script | As long as the VM | The global script and every screen |
| `int x` at the top of a screen script | Starts again each time the screen loads | That screen |
| `static int x` in a screen script | As long as the VM | That screen |
| `persist` in either place | Across power-off, through your `load` and `save` hooks | As its scope |

The compiler and the VM apply these rules:

- A screen sees the functions and variables of the global script. The scripts of one screen share
  a scope. A screen with no script of its own still reaches the global functions, so
  `onclick="shared"` in `plain.xml` runs `shared()` from `global.muis`.
- A screen variable with the name of a global variable hides it, and the compiler gives a
  warning.
- `static` in the global script has no effect, and the compiler gives a warning.
- When the global script and the current screen both have a function of one name, as for an
  event that the firmware raises, both run, and the global one runs first.
- A page change stops every timer, including a timer that the global script started.

The firmware test `studio/tests/muis/bundle_harness.c` shows the first two rows of the table. The
global variable `presses` is 1 after one click on the `main` screen. On the `second` screen, the
handler reports `1000 + visits + presses`, and the test reads 1002 and then 1003: `visits`
started at 0 on that screen, and `presses` kept its value from the other screen.

> **Note:** TinyScript, the other script engine, has no global script. Every page starts with a
> clean script state. A firmware uses one of the two engines, not both.

## Script memory

The VM allocates nothing. You give it one block of memory when you start the engine. The
following snippet, adapted from the same test, starts the scripts of a bundle.

```c
static uint32_t memory[512];                /* 2,048 bytes, aligned to 4 */
mui_rt_sc_config_t config;
memset(&config, 0, sizeof config);
config.memory = memory;
config.memory_size = sizeof memory;
config.boards = board_api_table;            /* from the generated board_api.c */
config.board_count = BOARD_API_COUNT;

mui_rt_set_bundle(&mui_ui);
if (mui_rt_sc_start(&mui_ui, &config) == MUI_SC_OK) mui_rt_navigate(MUI_SCREEN_MAIN);
```

Call `mui_rt_sc_start()` after `mui_rt_set_bundle()` and before the first `mui_rt_navigate()`. To use
it, build `rt/sc/mui_rt_sc.c` and `rt/sc/mui_sc_vm.c` into your firmware.

The block holds the following parts:

- **The variables** of the global script and of every screen. All screens' variables take RAM all
  the time, including those of screens that don't show.
- **The local variables** of the functions that run.
- **For a bundle in external storage only:** a copy of the first part of the image, and a buffer
  for the code of one screen.

The last part exists because the VM runs code from memory that the CPU can address. The image is
split into a first part, with the tables and the global script's code, and then the code of each
screen. If the image is in memory, the VM runs it in place and copies nothing. If the image is in
external storage, `mui_rt_sc_start()` copies the first part into your block, and each page change
reads the code of the new screen into the buffer. The buffer has the size of the largest screen's
code.

`mui_rt_sc_start()` returns a status that you must check. The following table lists the ones that
concern a bundle.

| Status | Meaning | What to do |
|---|---|---|
| `MUI_SC_OK` | The scripts are ready. | Navigate to the first page. |
| `MUI_SC_E_NAME` | The bundle has no script entry. | Nothing, if your screens have no typed scripts. |
| `MUI_SC_E_MEMORY` | The block is too small. | Give a larger block. |
| `MUI_SC_E_BOARD` | The scripts were compiled for other `board` functions than the firmware has. | Don't show the bundle. |
| `MUI_SC_E_IMAGE` | The image is damaged, or another version made it. | Don't show the bundle. |

> **Important:** The runtime doesn't unload a bundle whose scripts it refused. Its screens still
> load, without scripts. Your firmware decides what to show instead.

## What is designed and not built

[Compiled screens, the bundle, and script scopes](../SCREEN_BUNDLE_DESIGN.md) is a design page.
The parts that this chapter describes are in the code and have tests. The following items are in
the design, or follow from it, and are not built:

- **Templates in compiled screens.** A script that adds elements needs XML text and the parser.
  A compiled form of a template is not designed.
- **Compression of compiled screens.** The packed format is for XML text only.
- **Fonts and images by name.** The bundle stores them, and the runtime doesn't fetch them from
  it without your resolver.
- **Timers that outlive a page.** The design says that timers of the global script keep running.
  In the code, a page change stops every timer.
- **Hardware.** Nothing in this repository has run on a physical board. The bundle tests run on
  a PC, with external storage simulated by an array and a `read_async` function that copies
  from it.

Two details of the design page differ from the code. The page says that a table entry ends with
2 spare bytes, and the code stores the screen number in the first of them. The page shows the
generated arrays as plain `uint8_t` arrays, and Studio writes them as unions.

## What to remember

- A screen has three stored forms. A packed document saves about a third of the space and costs
  1,016 bytes of flash and 1 KB of heap while it loads. A compiled screen saves little space, and
  it lets you leave out the XML parser with `MUI_RT_XML=0`.
- A bundle is a header, a table of hashed names, and four sections. It takes no RAM for its
  table, it needs no filesystem, and it can be one file or one file for each section.
- `mui_rt_navigate()` asks for a page and `mui_rt_tick()` applies the change. The new page loads
  before the old one unloads, and a page that fails to load leaves the old one in place.
- Global variables live as long as the VM, and plain screen variables start again each time the
  screen loads. All of them come from the one block of memory that you give to
  `mui_rt_sc_start()`.

Next, [The three outputs](10-three-outputs.md) explains what mUI Studio writes for C code, for
runtime documents, and for a bundle, and how to choose among them.
