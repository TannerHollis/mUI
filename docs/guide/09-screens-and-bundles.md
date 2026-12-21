# Screens and bundles

You make a screen in mUI Studio. Before the device shows it, a compiler on your computer turns it
into a compiled screen. A bundle then collects the compiled screens, scripts, fonts, images, and
data of a project in one file that the runtime searches by name.

This chapter explains what a compiled screen is and what it costs, and how a bundle is laid out,
written, opened, and placed in memory.

> **In this chapter:** You learn the following:
>
> - What a compiled screen holds, and what it costs.
> - How a bundle is laid out, written, opened, split, and placed in memory.
> - How the runtime changes pages, and what happens to a page that fails to load.
> - Which variables a global script and a screen script share, and where script memory comes from.
> - Which parts of the bundle design are built, and which are not.

## Compiled screens

A device loads only compiled screens. The following figure shows the path of a screen from Studio
to the device.

![Studio saves the screen in the project, the compiler on the computer turns it into a compiled screen, and the device loads it with mui_rt_load_screen() or from a bundle](figures/09-screen-forms.svg "From Studio to the device, with the sizes of the worked example")

A compiled screen is a list of *operations* that the compiler resolved on your computer. Tag names
become numbers, `<style>` rules and classes become each element's own values, and colors,
percentages, and lists become numbers. The device runs each operation with no parser and no lookup
by name. `mui_bundle_compile_screen()` in `rt/tools/mui_screen_write.c` writes a compiled screen.
Studio calls it when it builds a bundle, and the `mui_screen` tool calls it from the command line.
On the device, `mui_rt_load_screen()` in `rt/src/mui_rt.c` loads it, and
[Runtime screens](07-runtime-screens.md#compile-and-load-a-screen) shows the call.

The following table shows the layout. All numbers are little-endian.

| Part | Contents |
|---|---|
| Header, 16 bytes | The magic `MUV2`, the format 2, the needs in 3 bytes, the file size in 4 bytes, the window in 2 bytes (the most bytes from the start of an operation to the end of its last string, at most 288), the deepest nesting in 1 byte, and 1 spare byte |
| Operation | 1 byte of code, 2 bytes of length, and the data |

The main operations are `NEW`, with a tag number and that tag's own arguments, and `END`, which
ends the newest element. Between them, an element can have `RECT` for its position and size,
`FLAGS`, `TOUCH`, `OPACITY`, `FONT`, `ID`, `HANDLERS`, `PLACE` for a flex item or a grid cell,
`STYLE`, and `TEXT`. Every element has a `RECT`, even with no `x`, `y`, `w`, or `h`, because the
runtime always sets the position and the size. For every code and its data, see
[The format](../SCREEN_BUNDLE_DESIGN.md#the-format).

Keep the following properties in mind:

- **Values are resolved.** The device reads numbers, not `"#336699"` or `"50%"`. A percentage is a
  flag on the value, which the device applies to the size of the parent.
- **Comments, white space, and rules don't survive.** The compiler folds `<style>` rules and
  `class` attributes into each element, and drops comments and text that is only white space. The
  text of a `<script>` goes into the bundle's scripts, not the screen.
- **The header says what the screen needs.** The *needs* are the `MUI_RT_NEED_*` bits of the
  features that the screen uses. The loader refuses a screen that needs a feature that the firmware
  leaves out, and a screen of another format.
- **The loader allocates nothing.** From memory that the processor maps, it reads the operations
  in place. From external storage, it reads each one through a fixed window on the stack. It
  refuses a screen that nests deeper than `MUI_RT_DEPTH_MAX`, with the tag `depth`, or whose window
  is larger than `MUI_RT_WINDOW`, with the tag `window`. The compiler refuses an element whose
  strings pass 288 bytes.
- **The loader checks the data.** It checks every length, the nesting, and every read of an
  argument: a read past the end of an operation gives 0 or an empty string. Damaged data gives
  `MUI_RT_E_READ`, and the partial screen is discarded.
- **A missing tag fails on the device.** A `NEW` whose tag number isn't registered gives
  `MUI_RT_E_TAG`, because only the device knows which tags it registered.
- **The compiler and the tags are two halves of one format.** Each tag's `create` reads its
  arguments in the order that the compiler writes them. Compile your screens again when you update
  the library.

### Worked example: the size of a compiled screen

The screen is `mUI-Studio/tests/muis/main.screen`: three buttons, a label, a slider, and a script of 8
lines. Its markup has 662 bytes, and its compiled screen has 233 bytes, measured with the
`mui_screen` tool. The script isn't in the 233 bytes: it goes into the bundle
as compiled code.

You can check a small screen by hand. The following screen has 84 bytes of markup:

```xml
<mui>
  <button id="ok" x="10" y="10" w="80" h="30" text="OK" onclick="go"/>
</mui>
```

It compiles to 64 bytes:

| Part | Bytes |
|---|---|
| Header | 16 |
| `NEW` of `mui`: 3, the tag number, and one argument | 5 |
| `RECT` of `mui`, with no values | 4 |
| `NEW` of `button`: 3, the tag number, and `OK` with its zero | 7 |
| `RECT` of `button`: 3, the mask, and four 2-byte values | 12 |
| `ID`: 3 and `ok` with its zero | 6 |
| `HANDLERS`: 3, then `go` and two empty names, each with its zero | 8 |
| `END` of `button` | 3 |
| `END` of `mui` | 3 |
| Total | 64 |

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
| Header, 36 bytes | The magic `MUB1`, the version 4, the section count, the entry count, a CRC-32, the file size, and the offset of each of the five sections |
| Table, 16 bytes for each entry | The hash of the name, the offset in its section, the size, the kind, the section, and the screen number |
| Sections | Screens, scripts, fonts, images, and data, in this order. The CRC-32 of each data asset follows its bytes. |

An entry has one of five kinds: `MUI_BUNDLE_SCREEN` (a compiled screen), `MUI_BUNDLE_SCRIPT`,
`MUI_BUNDLE_FONT`, `MUI_BUNDLE_IMAGE`, and `MUI_BUNDLE_DATA`. One name can have one entry of each kind.

Keep the following properties in mind:

- **The device keeps no names.** The table stores a 32-bit FNV-1a hash of each name. The table is
  sorted by hash and then by kind, and `mui_bundle_find()` searches it with a binary search.
- **The table takes no RAM.** The reader keeps no copy. It reads one 16-byte entry at a time.
- **The CRC covers the table, not the data.** It covers the header after the CRC field and all
  entries. A compiled screen has a check of its own, and
  `mui_asset_verify()` checks a font or an image. `mui_rt_asset_verify()` checks a data asset against
  the CRC-32 that follows it.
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
project. [The two outputs](10-two-outputs.md) lists the files that Studio writes.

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

For external storage, call `mui_rt_storage_init()` with your driver first. The bundle functions read
through that driver and wait for each read, so call them from the main loop.
[Port mUI to your board](11-porting.md) describes the driver.

To get an entry yourself, call `mui_bundle_find()`. It gives you an `mui_asset_t` and a size:

```c
mui_asset_t font;
uint32_t size;
if (mui_bundle_find(&ui, "ui_font", MUI_BUNDLE_FONT, &font, &size)) { /* ... */ }
```

> **Limitation:** The runtime doesn't look up fonts and images in the bundle by itself. A screen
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

- A bundle, which you set with `mui_rt_set_bundle()`. The runtime looks here first.
- A function that returns a compiled screen for a name, which you set with `mui_rt_set_pages()`.
  The runtime asks it for a name that the bundle doesn't have.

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
3. It unloads the old page, and puts the old name on the back stack.
4. It loads the new page.

Keep these rules in mind:

- **One page at a time.** The old page unloads before the new one loads, so the screen's memory
  holds only one page.
- **A page that fails to load brings the old one back.** The runtime loads the old page again.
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
  `onclick="shared"` in `plain.screen` runs `shared()` from `global.muis`.
- A screen variable with the name of a global variable hides it, and the compiler gives a
  warning.
- `static` in the global script has no effect, and the compiler gives a warning.
- When the global script and the current screen both have a function of one name, as for an
  event that the firmware raises, both run, and the global one runs first.
- A page change stops every timer, including a timer that the global script started.

The firmware test `mUI-Studio/tests/muis/bundle_harness.c` shows the first two rows of the table. The
global variable `presses` is 1 after one click on the `main` screen. On the `second` screen, the
handler reports `1000 + visits + presses`, and the test reads 1002 and then 1003: `visits`
started at 0 on that screen, and `presses` kept its value from the other screen.

## Script memory

The scripts run in one block of memory. Give your own when you start the engine, or leave
`memory` at `NULL` to use the block that `MUI_RT_MEM_SCRIPT` chooses, which
[Memory](04-core.md#memory) describes. The VM allocates nothing after that. The following snippet, adapted from the same test, starts the scripts of a bundle.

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

- **Compression of compiled screens.** A compiled screen is stored as it is.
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

- You make a screen in Studio, and a compiler on your computer turns it into operations. The device
  loads only compiled screens, so it needs no text parser to show them.
- A bundle is a header, a table of hashed names, and five sections. It takes no RAM for its
  table, it needs no filesystem, and it can be one file or one file for each section.
- `mui_rt_navigate()` asks for a page and `mui_rt_tick()` applies the change. The new page loads
  before the old one unloads, and a page that fails to load leaves the old one in place.
- Global variables live as long as the VM, and plain screen variables start again each time the
  screen loads. All of them come from the one block of memory that you give to
  `mui_rt_sc_start()`.

Next, [The two outputs](10-two-outputs.md) explains what mUI Studio writes for C code and for
a bundle, and how to choose among them.
