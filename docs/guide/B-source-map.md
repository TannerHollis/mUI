# Source map

This appendix says what each source file does, and where to start for a change.

## Where to start

If you want to change something, start in the file that the following table names.

| To change | Start in |
| --- | --- |
| How a widget looks or reacts | `src/widgets/<widget>.c` |
| The colors of a preset | `src/mui_obj.c`, at the top |
| Which object gets a touch or a key | `src/mui_obj.c`, `pointer()` and `mui_input_key()` |
| What is redrawn, and how bands are cut | `src/mui_display.c` |
| How text is measured and drawn | `src/mui_image.c` |
| How a pixel format stores and blends pixels | `src/mui_2d.c` |
| A build option or its default | `include/mui/mui_config.h` |
| The format of a font or an image | `tools/mui_bake.c`, `src/mui_image.c`, and [Asset formats](../ASSETS.md) |
| A tag or an attribute | `rt/src/mui_rt_tags.c` or `rt/src/mui_rt_widgets.c`, and `rt/src/mui_rt_schema.c` |
| A property that scripts read or write | `rt/src/mui_rt_props.c` |
| The typed script language | `rt/sc/mui_sc_compile.c`, and `rt/sc/mui_sc_vm.c` if it needs a new instruction |
| What the C export writes | `studio/src/core/StaticExporter.cpp` |
| The toolbox or the property groups of Studio | `studio/src/core/Schema.cpp` |

## Public headers

The following table lists the headers that your firmware can include.

| File | What it has |
| --- | --- |
| `include/mui/mui.h` | The C interface of the core, with the rules of each function |
| `include/mui/mui.hpp` | The C++ wrapper |
| `include/mui/mui_config.h` | Every build option and its default |
| `rt/include/mui/mui_rt.h` | The runtime: load a screen, register tags, handlers, pages, and timers |
| `rt/include/mui/mui_bundle.h` | The bundle: find a screen or an asset by its name |
| `rt/include/mui/mui_rt_ts.h` | The TinyScript engine |
| `rt/include/mui/mui_rt_assets.h` | Data assets that scripts and firmware read by name |
| `rt/include/mui/mui_rt_sc.h` | The engine for compiled, typed scripts |
| `rt/include/mui/mui_xml.h` | The markup reader that the compiler and `mui_rt_append()` use |
| `rt/include/mui/mui_rt_schema.h`, `rt/include/mui/mui_rt_lang.h` | Tables that describe the tags and the script language, for tools such as Studio |

## The core

The files in `src` make up the core.

| File | Lines | What it does |
| --- | ---: | --- |
| `mui_obj.c` | 954 | The object tree, the styles, the drawing order, input, and focus |
| `mui_image.c` | 930 | Baked images and fonts, text, and the font cache |
| `mui_2d.c` | 309 | The pixel formats, fills, copies, blends, and the accelerator hooks |
| `mui_draw.c` | 244 | Shapes: rounded boxes, borders, gradients, shadows, and lines |
| `mui_display.c` | 249 | Changed areas, bands, and the refresh |
| `mui_arc.c` | 195 | Rings and arcs |
| `mui_asset.c` | 188 | Assets in memory, and reads from external storage |
| `mui_anim.c` | 169 | The animator and its curves |
| `mui_scan.c` | 125 | Lines on request, for video output |
| `mui_sys.c` | 73 | Memory, the clock, and errors |
| `mui_kinetic.c` | 125 | Flick scrolling, and the bounce at the ends |
| `mui_internal.h` | | What these files share |
| `widgets/*.c` | 2,933 | One file for each widget, named after it |

## The runtime

The following table lists the files of the runtime, in `rt`.

| File | Lines | What it does |
| --- | ---: | --- |
| `src/mui_rt.c` | 1,187 | Builds widgets from a compiled screen, applies styles, and owns the memory of a screen |
| `src/mui_rt_tags.c` | 326 | One object for each tag, except those in `mui_rt_widgets.c` |
| `src/mui_xml.c` | 306 | The markup reader, for elements that a script or `mui_rt_append()` adds |
| `src/mui_rt_nav.c` | 138 | Pages: named screens that replace each other |
| `src/mui_rt_bundle.c` | 143 | Reads a bundle |
| `src/mui_rt_assets.c` | 54 | Finds and reads data assets |
| `src/mui_rt_props.c` | 125 | Reads and writes properties by name, for the script engines |
| `src/mui_rt_script.c` | 97 | Timers, C functions for scripts, and the log |
| `src/mui_rt_schema.c` | 122 | The table of tags and attributes |
| `src/mui_rt_lang.c` | 76 | The table of the script language |
| `src/mui_rt_widgets.c` | 294 | The `scrollview` and `listbox` tags, in a separate file so that a firmware without them stays small |
| `ts/tinyscript.c`, `ts/mui_rt_ts.c` | 2,575 | The TinyScript interpreter, and its connection to the runtime |
| `sc/mui_sc_compile.c` | 2,917 | The compiler of the typed language, from source to bytecode |
| `sc/mui_sc_vm.c` | 911 | The virtual machine that runs the bytecode on the device |
| `sc/mui_sc_emit.c` | 822 | Writes the bytecode as C |
| `sc/mui_rt_sc.c` | 346 | Connects the virtual machine to the runtime |
| `sc/mui_sc_xml.c` | 58 | Lists the elements of a screen for the compiler |

Only `mui_sc_vm.c` and `mui_rt_sc.c` of the typed language go into a firmware. The compiler runs on your PC.

## Tools

The following tools run on your PC.

| File | What it does |
| --- | --- |
| `tools/mui_bake.c` | Converts fonts and images, and packs them into one file for a flash chip |
| `rt/tools/mui_screen_write.c`, `rt/tools/mui_screen.c` | Compiles a screen, as a function and as a command-line tool |
| `rt/tools/mui_bundle_write.c` | Writes a bundle |
| `rt/tools/mui_board_api.c` | Writes the C that joins board declarations to your firmware |
| `rt/tools/mui_sc_export.c` | Writes typed scripts as C |
| `rt/tools/mui_rt_schema_md.c` | Writes the tables of the tag reference from the code |

## Studio

Studio has three layers. The following table lists the main files of each one, in `studio/src`.

| File | What it does |
| --- | --- |
| `core/Document`, `core/Commands`, `core/XmlIO` | The screen that you edit, every change as an undo step, and the file |
| `core/Schema` | What Studio knows about each tag |
| `core/Project` | The project file: the display, the memories, the screens, and the resources |
| `core/Exporter`, `core/MemoryMap` | Builds fonts and images, and places them in the memories |
| `core/StaticExporter`, `core/TsToC` | The C export of the screens and of the scripts |
| `core/BundleBuilder` | The bundle |
| `core/ScriptProgram`, `core/ScriptIntel`, `core/ScriptCheck` | Checks scripts while you type, and completes names |
| `core/EventTester` | Runs board events in the scripts without a board |
| `render/Renderer`, `render/Quantizer` | Draws the canvas with the library, and reduces the colors to those of the display |
| `ui/MainWindow` | The window, the menus, and the tabs |
| `ui/DesignCanvas`, `ui/PropertyGrid`, `ui/ScriptEdit` | The canvas, the property panel, and the script editor |

## Tests, examples, and the rest

The following table lists the remaining folders.

| Path | What it holds |
| --- | --- |
| `tests/` | Tests, fuzzers, checksums of reference scenes, and size checks |
| `studio/tests/` | Tests of the editor and of the code that it exports |
| `sim/main.cpp`, `sim/rt_demo.c` | The simulator and the runtime demo |
| `examples/baremetal/` | A build for an Arm Cortex-M |
| `examples/runtime/` | The pages of the runtime demo, and the snippets of the script examples |
| `docs/guide/examples/` | The programs of this guide |
| `resources/` | The font and the images of the simulator and the tests |
| `third_party/` | SDL for the simulator, and libschrift and lodepng for `mui_bake` |

The earlier C++ implementation is on the `master` branch.
