# The three outputs

mUI Studio turns one project into three kinds of output: C code, documents for the runtime, and a
screen bundle. All three come from the same XML screens, scripts, fonts, and images. They differ
in what your firmware links, in what they cost, and in how you change a screen after the product
ships.

You choose an output for each product, not for each project, and you can change your mind later
without drawing a screen again. This chapter explains each output and ends with a table and a
short guide to the choice.

> **In this chapter:** You learn the following:
>
> - Which files each output writes, and which command writes them.
> - What your firmware links and what you write yourself for each output.
> - What each output costs in flash and RAM, where the repository has a measurement.
> - What each output can't do, and how you change a screen after the product ships.

## One project, three outputs

The following figure shows the three outputs and what the firmware links for each.

![A project fans out into C code, runtime documents, and a screen bundle, and each needs a different part of the library](figures/10-three-outputs.svg "One project, three outputs")

The following table names the command for each output. All three commands are in the **Project**
menu.

| Output | Command | Where the files go |
|---|---|---|
| C code | **Export C Code** (F8) | The `c` folder in the output folder |
| Runtime documents | **Build Resources** (F7), with a document memory chosen | The `.bin` file of that memory, and `assets.h`, in the output folder |
| Screen bundle | **Build Bundle** (Shift+F7) | The `bundle` folder in the output folder |

The output folder is the one that the project names, such as `build`, next to the project file.

> **Note:** The outputs are not exclusive on disk. **Build Resources** always bakes the fonts and
> images into one `.bin` file for each memory, and **Export C Code** runs that step too. What you
> choose is which files you compile and program.

The command-line tool `studio_export_c` in `studio/tools/export_c.cpp` writes two of the outputs
without the window. With a project file alone, it writes the C code. With `--bundle` or `--split`,
it builds the bundle. Studio's tests use it to produce the files that this chapter quotes.

## C code

The C export, which the documents also call the static export, writes your screens as C functions
that create widgets. The device runs no XML parser and no script interpreter. Your firmware links
the core and nothing from `rt/`.

### What Studio writes for C code

The following table lists the files in the `c` folder.

| File | What it holds |
|---|---|
| `config.h` | The library features that your screens use, and nothing else. Studio writes it again on every export. |
| `ui.c`, `ui.h` | The widget tree of each screen, `ui_init()`, `ui_show()`, and `ui_tick()`. An element with an `id` is a global pointer such as `ui_main_title`. |
| `ui_script.c`, `ui_script.h`, `muis.c`, `muis.h` | For TinyScript: your scripts turned into C, and a small support layer. |
| `muis_scripts.c`, `muis_scripts.h` | For the typed script language: your scripts as plain C, with no VM and no bytecode. |
| `ui_assets.c`, `ui_assets.h`, `assets.h` | Your fonts and images, at the addresses where Studio placed them. |
| `ui_hooks.h` | The functions that you write. |
| `ui_port.c`, `ui_port.h` | The functions that only your board can provide. Studio writes `ui_port.c` once and never overwrites it. |
| `README.txt` | The build steps for this project. |

A project gets either the TinyScript files or the typed-script files, not both, because the C
export takes one script language.

### What the firmware needs for C code

Compile the core (`src/*.c` and `src/widgets/*.c`) and the exported files with
`-DMUI_CONFIG_FILE=\"config.h\"`. Program each `.bin` file at its base address. Then call
`ui_init()` once, and call `ui_tick()` and `mui_refresh_step()` from your main loop.

You write the following functions:

- **Board functions** in `ui_port.c`: `ui_port_flush()` sends a band of pixels to the display,
  and `ui_port_read()` reads external memory.
- **Handlers** that a screen names and no script defines. For `onclick="save"`, you write
  `void ui_on_save(mui_obj_t *obj, mui_event_t event)`.
- **Native functions** that a TinyScript script calls with `call()`, such as
  `int32_t ui_native_backlight(const char *argument)`.
- **Storage for `store`**, if a TinyScript script uses it: `ui_store_get()` and `ui_store_set()`.
- **For typed scripts**, the functions at the end of `muis_scripts.h` that your scripts use: the
  `board_<name>()` functions, `muis_print()`, and `muis_load()` and `muis_save()` for `persist`
  variables.

### What C code costs

The C export is the smallest output, because `config.h` turns off every widget and feature that no
screen uses. The repository measures the core, not an exported project. The following table gives
the two ends of the range.

| Build | Flash | Static RAM |
|---|---|---|
| Core, every feature on | 50,848 bytes | 967 bytes |
| Core, optional features off | 28,454 bytes | 516 bytes |

Both rows are for Cortex-M0 with clang 22 and `-Os`, in the RGB565 format, before the linker drops
the widgets that a program doesn't use. They don't include band buffers or objects. For the
commit of the measurement, see [Sizes](06-widgets-and-style.md#sizes).

The script support for TinyScript adds only what the scripts use. The following table lists the
parts that [Export a project as C code](../../studio/EXPORT.md) measured on a Cortex-M0+ with GCC
13 at `-Os`.

| Script feature | Flash | RAM |
|---|---|---|
| `on` handlers | 221 bytes | 4 bytes, and 24 bytes for each element that has an `on` |
| `store` | 125 bytes | None |
| `add`, `append`, `remove`, and `clear` | 104 bytes, and 96 to 228 bytes for each template | None |
| `bind` | About 1,340 bytes | 560 bytes for 8 bindings and 24 watched elements |

> **Limitation:** The repository has no size check for a whole exported project, so this guide
> can't give a total for one.

### What C code can't do

The export accepts a subset of what the runtime accepts. Studio reports each item when it builds,
with the file and the line, and the script editor marks it with a "C export" warning.

For TinyScript, the limits are these:

- **No XML that a script builds at run time.** `add()` and `append()` need the XML as a text in
  the script, because Studio turns each text into a C function. The `$1` to `$9` slots of
  `add()` don't export either.
- **An array's length must be a number.** `array a[8]` exports, and `array a[n + 1]` doesn't.
- **A function can't use its caller's variables.** The runtime allows it, and C doesn't.
- **A closed dialog is skipped.** The export has no way to open a dialog later, so it exports only
  a `dialog` that has `open="true"`, and warns about the others.
- **No rules at run time.** Studio folds `class` attributes and `<style>` rules into each
  element when it exports. The exported code has no classes and no rules.

For the typed script language, the export translates the same bytecode that the VM runs, so the
scripts behave the same, with two differences. There is no step limit, so a loop that never ends
is not stopped. A script that calls `append()` or `add()` doesn't export, because those need the
XML parser, and Studio tells you to use the bundle.

Every function and text of `muis_scripts.c` carries `MUIS_CODE(n)` or `MUIS_DATA(n)`, where `n` is
the number of the screen, and 0 is the global script. Both are empty unless you define them before
the file. To place each screen's script in its own linker section with GCC, define them as follows:

```c
#define MUIS_CODE(screen) __attribute__((section(".muis_code." #screen), noinline))
#define MUIS_DATA(screen) __attribute__((section(".muis_data." #screen)))
```

A project with scripts in both languages doesn't export. Studio asks you to change the others to
type `muis`.

For the full list with a way around each limit, see [What the export doesn't
do](../../studio/EXPORT.md#what-the-export-doesnt-do) and [The subset for a static
export](../RUNTIME_EXPORT.md).

### Change a screen that is C code

A screen is code. To change one, you export again, build the firmware, and program the device.
Fonts and images are in `.bin` files at fixed addresses that `assets.h` gives the firmware, so a
changed asset needs a new firmware too, unless it keeps its address and size.

## Runtime documents

This output stores each screen as an XML document, plain or packed, in one of the project's
memories. The firmware links the runtime, which parses a document into widgets when the program
runs. [Runtime documents](07-runtime-documents.md) describes the documents, and [Screens and
bundles](09-screens-and-bundles.md) describes the packed form.

### What Studio writes for documents

To turn the output on, do the following:

1. Choose **Project > Project Properties**, and open the **Output** tab.
2. In **Store screens as documents in**, choose the memory that holds the documents.
3. To pack the documents, select **Compress the documents**.
4. Press F7.

Studio bakes the fonts and images of each memory into `<memory>.bin`, and then appends each
screen to the `.bin` file of the document memory. Each document starts on a multiple of the
memory's alignment. `assets.h` gets four macros for each screen. The following lines are from the
`assets.h` of the test project in `studio/tests/export`, whose memory `qspi` is external and has
an alignment of 4,096 bytes.

```c
/* The screen "main-menu" as a plain document, for mui_rt_load(). */
#define MUI_DOC_MAIN_MENU_ADDR 0x9001A000u
#define MUI_DOC_MAIN_MENU_SIZE 208u
#define MUI_DOC_MAIN_MENU_ORIGINAL_SIZE 208u
#define MUI_DOC_MAIN_MENU MUI_ASSET_EXT(0x9001A000u)
```

The macro name comes from the file name of the screen, in capitals, with every other character
turned into an underscore. If two screens would get the same macro, Studio stops and asks you to
rename one.

### What the firmware needs for documents

Your firmware links the core, the runtime in `rt/src`, and a script engine if the documents have
scripts. For TinyScript, the engine is `rt/ts/mui_rt_ts.c` and `rt/ts/tinyscript.c`. You write the
following:

- **The list of tags.** Pass the tags that your documents use to `mui_rt_register()`. A tag that
  you don't list is not linked.
- **The load call.** For a document in external storage, call `mui_rt_load_asset()` or, for a
  packed document, `mui_rt_load_packed()`, with the `MUI_DOC_` macro and its `_SIZE`. For a
  document in memory that the CPU can address, `mui_rt_load()` also works.
- **A resolver** for the fonts and images that the documents name, with `mui_rt_set_resolver()`.
- **Handlers and native functions** that the documents name, and the storage driver for an
  external memory.

The following lines load the document above from external storage.

```c
mui_asset_t doc = MUI_DOC_MAIN_MENU;
mui_rt_error_t error;
mui_rt_doc_t *page = mui_rt_load_asset(mui_screen(), &doc, MUI_DOC_MAIN_MENU_SIZE, &error);
```

> **Limitation:** Navigation by name with `mui_rt_set_pages()` takes a function that returns a
> pointer to plain XML text. It suits documents in memory that the CPU can address. For a
> packed document, or a document in external storage, you call the loader yourself, or you use a
> bundle.

### What documents cost

The following table gives the measured size of a whole firmware: the core, the runtime, two tags, and
the script engine, linked together.

| Build | Flash | Static RAM |
|---|---|---|
| Firmware with two tags and TinyScript, every feature on | 45,970 bytes | 5,084 bytes |
| Firmware with two tags and TinyScript, optional features off | 41,594 bytes | 4,788 bytes |
| The loader of packed documents, if you call it | 1,016 bytes more | A 1 KB window from the heap while a document loads |

The numbers are for Cortex-M0+ with GCC 13 and `-Os`, from [Measure the size](13-build-test-extend.md#measure-the-size) and
[Compressed documents](../COMPRESSED_DOCUMENTS.md). The size checks in `tests/CMakeLists.txt` fail
when the test firmware grows past a budget: 65,536 bytes of flash and 5,200 bytes of RAM for the
first row, 41,600 and 4,900 for the second, and 46,200 bytes of flash with the packed loader. Each
tag that you register adds its widget. The checks compile and measure a firmware, and they don't
run it on a board.

Packing pays off above about 2.9 KB of documents. Below that, the loader costs more flash than the
documents save, and Studio's build output warns you.

### What documents can't do

- **Typed scripts don't run from a document.** The engine for the typed script language runs
  bytecode from a bundle. A `<script type="muis">` in a document is text that this engine doesn't
  compile. Use TinyScript with this output, or use a bundle.
- **No lookup by name.** The firmware knows each document by an address and a size from
  `assets.h`.
- **Every page starts with a clean script state.** TinyScript has no global script. Keep state
  that must outlive a page in your C code, or in `store`.

### Change a screen that is a document

A document is data, so a new screen needs no new code. You program the `.bin` file of the document
memory again. The limit is `assets.h`: the address and the size of each document are constants
that the firmware compiled in. A document that changes its size has a new `_SIZE`, and it can
move the documents after it. If you want to update documents without the firmware, you need your
own table of addresses and sizes in the storage. The repository doesn't provide one for this
output. A bundle does.

## Screen bundle

A bundle holds the screens in compiled form, the bytecode of the typed scripts, and the baked fonts
and images, in one file with a table of names. [Screens and bundles](09-screens-and-bundles.md)
explains the format and the functions. This section covers what Studio writes and what it costs.

### What Studio writes for a bundle

To build a bundle, do the following:

1. Choose **Project > Project Properties**, and open the **Output** tab.
2. In **Bundle**, choose **One file, ui.bin** or **One file for each section**.
3. In **Bundle memory**, choose where you program the bundle. For a split bundle, you can give
   each section its own memory.
4. Press Shift+F7.

The following table lists the files in the `bundle` folder.

| File | What it holds |
|---|---|
| `bin/ui.bin` | The whole bundle. |
| `bin/ui_table.bin`, `bin/ui_screens.bin`, `bin/ui_scripts.bin`, `bin/ui_fonts.bin`, `bin/ui_images.bin` | A split bundle: the table, and one file for each section that isn't empty. |
| `bin/ui_bundle.h` | The address and size of each file, and the names of the screens as `MUI_SCREEN_` macros. |
| `bin/ui_bundle.c` | For a split bundle, the `mui_bundle_t` descriptor that you give to `mui_rt_set_bundle()`. |
| `bin/ui_storage.c` | For a memory that the CPU can't read, a storage driver for you to fill in. Studio doesn't overwrite it. |
| `board_api.h`, `board_api.c` | If the project has board declarations, the functions that you write and the table that joins them to the scripts. |
| `c/ui_bundle_data.c`, `c/ui_bundle_data.h` | The same bundle as `const` arrays, with a macro for each array so that you can place it. |

Studio writes both the `.bin` form and the C-array form on every build. Use one of them.

### What the firmware needs for a bundle

Your firmware links the core and the runtime in `rt/src`, which includes the bundle reader
`mui_rt_bundle.c`. To run scripts, it also builds `rt/sc/mui_rt_sc.c` and `rt/sc/mui_sc_vm.c`, and
the generated `board_api.c`. You write the following:

- **The list of tags**, as for documents.
- **The start-up calls.** Open the bundle, give it to the runtime, start the scripts, and
  navigate to the first screen.
- **The `board_<name>()` functions** that `board_api.h` declares, and the `load` and `save`
  hooks if a script has a `persist` variable.
- **One block of script memory.**
- **A resolver** that gets fonts and images from the bundle with `mui_bundle_find()`.
- **The storage driver**, if a part of the bundle is in a memory that the CPU can't read.

If your firmware loads only compiled screens, set `MUI_RT_XML` to 0 to leave out the XML parser.

### What a bundle costs

> **Limitation:** The repository has no size check for a firmware with the bundle reader and the
> script VM, so this guide can't give a measured total. The following numbers are parts.

- [A typed script language and a screen bundle](../SCRIPT_LANGUAGE_DESIGN.md) reports the VM,
  linked alone for a Cortex-M0+ with GCC 13 and `-Os`, at about 11.7 KB of flash with `float`
  and about 6.7 KB with `MUI_SC_FLOAT=0`. That measurement doesn't include the code that joins the
  VM to the elements.
- The table of the bundle takes no RAM. The loader of a compiled screen uses a buffer of 385 bytes
  on the stack while it loads, with the default limits.
- Script memory is one block that you size. The test firmware for the fixture in
  `studio/tests/muis` gives 2,048 bytes for three screens.
- In flash or storage, a compiled screen is about the size of its XML. In the same fixture, three
  screens of 1,473 bytes of XML are 1,374 bytes compiled, the bytecode of all scripts is 885
  bytes, and the whole `ui.bin` is 2,361 bytes.

### What a bundle can't do

- **One script engine.** The engine for a bundle runs the typed language. If the project also has
  TinyScript scripts, they don't run, and Studio warns you when it builds.
- **No fonts and images by name without your resolver.** The bundle stores them, and the runtime
  asks your resolver for them.
- **Screen names must differ as macros.** Two screens whose names give the same `MUI_SCREEN_`
  macro stop the build.
- **At most 255 screens with scripts.**
- **The default parser limits.** Studio compiles screens with the default `MUI_XML_*` limits, so
  don't set lower ones on the board.

### Change a screen in a bundle

The firmware finds every screen by name, through the table. It holds one address: the start of
the bundle. To change a screen, you build the bundle again and program `ui.bin` at the same
address. The firmware doesn't change, if these conditions hold:

- The tags that the new screens use are registered in the firmware.
- The `board` functions that the new scripts declare are the ones that the firmware has, with the
  same types. The image records them, and `mui_rt_sc_start()` returns `MUI_SC_E_BOARD` when they
  differ. Your firmware then decides what to show.
- The script memory is large enough. `mui_rt_sc_start()` returns `MUI_SC_E_MEMORY` when it isn't.

If you use the C arrays instead of the `.bin` file, the bundle is part of the firmware image, and
you link the firmware again.

> **Note:** mUI reads storage and never writes it. Receiving a new bundle and programming it into
> flash is the job of your firmware or your programming tool.

### Worked example: one screen in three outputs

The project is Studio's test fixture in `studio/tests/muis`. It has three screens, a global script,
and board declarations. The example follows the smallest screen, `plain.xml`:

```xml
<mui>
  <button id="only" x="10" y="10" w="80" h="30" text="Only" onclick="shared"/>
</mui>
```

The handler `shared` is in the global script, `global.muis`, and it calls the board function
`report`, which `board.muis` declares:

```c
persist int boots;
void shared() { boots++; report(boots); }
```

**As C code.** `studio_export_c` writes the screen as a function in `c/ui.c`. The following lines
are the part that creates the button.

```c
o2 = mui_button_create(o1, "Only");
if (!o2) return false;
mui_obj_set_pos(o2, (int16_t)(10), (int16_t)(10));
mui_obj_set_size(o2, (int16_t)(80), (int16_t)(30));
ui_plain_only = o2;
mui_obj_set_callback(o2, ui_dispatch, (void *)&k_plain_h2);
```

`ui.h` declares `UI_SCREEN_PLAIN` and the pointer `ui_plain_only`. The script is C in
`c/muis_scripts.c`, and `muis_scripts.h` asks you for one function of your own:

```c
/* You write these. */
void board_report(int32_t value);
```

The test `studio/tests/muis/harness.c` compiles these files with the core, clicks the button, and
checks what `board_report()` received.

**As a runtime document.** The fixture has no document memory, so Studio writes no document for
it. With one, `assets.h` would get the four `MUI_DOC_PLAIN` macros in the form that
[What Studio writes for documents](#what-studio-writes-for-documents) shows, for a document of 92
bytes. The script is the part that doesn't carry over: `shared()` is in the typed language, which
a document doesn't run. In this output you write the handler in C and register it with
`mui_rt_set_handlers()`, or you write the script in TinyScript.

**As a bundle.** `studio_export_c --bundle` writes `bundle/bin/ui.bin`, 2,361 bytes. Its table has
four entries. The following table decodes them from the generated `c/ui_bundle_data.c`.

| Name | Kind | Section | Size | Screen number |
|---|---|---|---|---|
| `second` | `MUI_BUNDLE_SCREEN` | Screens | 671 bytes | 2 |
| `plain` | `MUI_BUNDLE_SCREEN` | Screens | 94 bytes | 0 |
| `main` | `MUI_BUNDLE_SCREEN` | Screens | 609 bytes | 1 |
| `main` | `MUI_BUNDLE_SCRIPT` | Scripts | 885 bytes | Not used |

The entry `plain` has the screen number 0, because the screen has no script of its own. Its
button still reaches `shared()`, which is in the global script. `bin/ui_bundle.h` gives the
firmware the names:

```c
#define MUI_SCREEN_MAIN "main"
#define MUI_SCREEN_PLAIN "plain"
#define MUI_SCREEN_SECOND "second"

#define MUI_UI_SIZE 2361u
```

`board_api.h` declares the same `board_report()` for you to write, and `board_api.c` holds the
table that `mui_rt_sc_start()` checks against the image. The test
`studio/tests/muis/bundle_harness.c` builds a firmware from these files, with `MUI_RT_XML` set to 1
and to 0, navigates to `MUI_SCREEN_PLAIN`, clicks the button, and checks what `board_report()`
received.

## Compare the outputs

The following table sets the three outputs side by side.

| | C code | Runtime documents | Screen bundle |
|---|---|---|---|
| Command | **Export C Code** (F8) | **Build Resources** (F7) | **Build Bundle** (Shift+F7) |
| A screen on the device is | Machine code | XML text, plain or packed | A compiled screen |
| The firmware links | The core | The core, the runtime, and the XML parser | The core and the runtime. The XML parser is optional. |
| Scripts run as | C | TinyScript, interpreted from the text | Typed scripts, as bytecode in a VM |
| Script language | TinyScript subset, or the typed language | TinyScript | The typed language |
| State across screens | Your C code, `store`, or the global script | Your C code or `store` | The global script |
| Screens found by | A C name, such as `UI_SCREEN_MAIN` | An address in `assets.h` | A name in the table |
| Measured flash, with the core | No total is measured | 41,594 to 45,970 bytes with two tags | Not measured as a whole |
| Elements from XML at run time | Only from text that the script writes out, in TinyScript | Yes | Only with the XML parser linked |
| Change a screen after shipping | New firmware | New documents, and new firmware if an address or a size changes | A new bundle at the same address |
| Tested on | A PC | A PC, and compiled and measured for Cortex-M0+ | A PC |

The global script is the file `global.muis`, which the code and [The script
language](08-script-language.md) call the root script.

## Choose an output

Start from how the product changes after it ships, and then from how much flash you have.

- **Choose C code** if the screens ship with the firmware and the flash is small. You pay only
  for the widgets that you use, and you link no parser and no interpreter. A firmware that never
  changes screens in the field has no reason to carry the runtime.
- **Choose a screen bundle** if screens must change without a firmware build, if several screens
  share state through a global script, or if you want the scripts checked against the board
  functions when the device starts. It needs the runtime and the script VM.
- **Choose runtime documents** if your screens use TinyScript, if your program builds screens
  from XML text at run time, or if you already load documents by address. Pack them when the total
  is above about 2.9 KB.

You can change the output during development. Studio's tests run the same screens through the
runtime and through the exported C code, with the same steps, and compare what they report.

> **Important:** None of the three outputs has run on a physical board. The tests for all three
> run on a PC. The firmware size checks compile and measure for Cortex-M0 and Cortex-M0+, and
> they cover the core and the runtime with TinyScript, not the C export or the bundle.

## What to remember

- One project gives C code (F8), runtime documents (F7), and a screen bundle (Shift+F7). The
  screens and assets are the same, and the firmware around them differs.
- C code links only the core and accepts a subset of the script language. The runtime outputs
  accept more and link the runtime: a whole test firmware with TinyScript and two tags is 41,594 to
  45,970 bytes of flash.
- Only the bundle finds screens by name, so only the bundle lets you replace screens at one fixed
  address without new firmware, as long as the tags and the `board` functions still match.
- The typed script language runs from a bundle or as exported C. TinyScript runs from documents
  or as exported C. A project uses one language for each output.

Next, [mUI Studio](11-studio.md) describes the editor: the window, the canvas, the panels, and the
commands that build these outputs.
