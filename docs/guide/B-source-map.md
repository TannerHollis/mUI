# Source map

This appendix says what each source file does, and where to start for a change.

## Where to start

If you want to change something, start in the file that the following table names.

| To change | Start in |
| --- | --- |
| How a widget looks or reacts | `src/widgets/<widget>.c` |
| The colors of a preset | `src/mg_obj.c`, at the top |
| Which object gets a touch or a key | `src/mg_obj.c`, `pointer()` and `mg_input_key()` |
| What is redrawn, and how bands are cut | `src/mg_display.c` |
| How text is measured and drawn | `src/mg_image.c` |
| How a pixel format stores and blends pixels | `src/mg_2d.c` |
| A build option or its default | `include/mui/mg_config.h` |
| The format of a font or an image | `tools/mg_bake.c`, `src/mg_image.c`, and [Asset formats](../ASSETS.md) |
| A tag or an attribute | `rt/src/mg_rt_tags.c` and `rt/src/mg_rt_schema.c` |
| A property that scripts read or write | `rt/src/mg_rt_props.c` |
| The typed script language | `rt/sc/mg_sc_compile.c`, and `rt/sc/mg_sc_vm.c` if it needs a new instruction |
| What the C export writes | `studio/src/core/StaticExporter.cpp` |
| The toolbox or the property groups of Studio | `studio/src/core/Schema.cpp` |

## Public headers

The following table lists the headers that your firmware can include.

| File | What it has |
| --- | --- |
| `include/mui/mui.h` | The C interface of the core, with the rules of each function |
| `include/mui/mui.hpp` | The C++ wrapper |
| `include/mui/mg_config.h` | Every build option and its default |
| `rt/include/mui/mg_rt.h` | The runtime: load a document, register tags, handlers, pages, and timers |
| `rt/include/mui/mg_bundle.h` | The bundle: find a screen or an asset by its name |
| `rt/include/mui/mg_rt_ts.h` | The TinyScript engine |
| `rt/include/mui/mg_rt_sc.h` | The engine for compiled, typed scripts |
| `rt/include/mui/mg_xml.h` | The XML parser, which you can also use alone |
| `rt/include/mui/mg_rt_schema.h`, `rt/include/mui/mg_rt_lang.h` | Tables that describe the tags and the script language, for tools such as Studio |

## The core

The files in `src` make up the core.

| File | Lines | What it does |
| --- | ---: | --- |
| `mg_obj.c` | 854 | The object tree, the styles, the drawing order, input, and focus |
| `mg_image.c` | 870 | Baked images and fonts, text, and the font cache |
| `mg_2d.c` | 275 | The pixel formats, fills, copies, blends, and the accelerator hooks |
| `mg_draw.c` | 244 | Shapes: rounded boxes, borders, gradients, shadows, and lines |
| `mg_display.c` | 227 | Changed areas, bands, and the refresh |
| `mg_arc.c` | 195 | Rings and arcs |
| `mg_asset.c` | 188 | Assets in memory, and reads from external storage |
| `mg_anim.c` | 169 | The animator and its curves |
| `mg_sys.c` | 66 | Memory, the clock, and errors |
| `mg_kinetic.c` | 64 | Flick scrolling |
| `mg_internal.h` | | What these files share |
| `widgets/*.c` | 2,896 | One file for each widget, named after it |

## The runtime

The following table lists the files of the runtime, in `rt`.

| File | Lines | What it does |
| --- | ---: | --- |
| `src/mg_rt.c` | 1,233 | Builds widgets from XML or from a compiled screen, applies styles, and owns the memory of a document |
| `src/mg_rt_tags.c` | 326 | One object for each tag |
| `src/mg_xml.c` | 306 | The streaming XML parser |
| `src/mg_rt_packed.c` | 156 | Loads a packed document |
| `src/mg_rt_nav.c` | 151 | Pages: named documents that replace each other |
| `src/mg_rt_bundle.c` | 140 | Reads a bundle |
| `src/mg_rt_props.c` | 123 | Reads and writes properties by name, for the script engines |
| `src/mg_rt_script.c` | 97 | Timers, C functions for scripts, and the log |
| `src/mg_rt_schema.c` | 97 | The table of tags and attributes |
| `src/mg_rt_lang.c` | 76 | The table of the script language |
| `ts/tinyscript.c`, `ts/mg_rt_ts.c` | 2,586 | The TinyScript interpreter, and its connection to the runtime |
| `sc/mg_sc_compile.c` | 2,818 | The compiler of the typed language, from source to bytecode |
| `sc/mg_sc_vm.c` | 834 | The virtual machine that runs the bytecode on the device |
| `sc/mg_sc_emit.c` | 771 | Writes the bytecode as C |
| `sc/mg_rt_sc.c` | 286 | Connects the virtual machine to the runtime |
| `sc/mg_sc_xml.c` | 58 | Lists the elements of a screen for the compiler |

Only `mg_sc_vm.c` and `mg_rt_sc.c` of the typed language go into a firmware. The compiler runs on your PC.

## Tools

The following tools run on your PC.

| File | What it does |
| --- | --- |
| `tools/mg_bake.c` | Converts fonts and images, and packs them into one file for a flash chip |
| `rt/tools/mg_rt_pack.c` | Packs a document |
| `rt/tools/mg_screen_write.c` | Compiles the XML of a screen |
| `rt/tools/mg_bundle_write.c` | Writes a bundle |
| `rt/tools/mg_board_api.c` | Writes the C that joins board declarations to your firmware |
| `rt/tools/mg_sc_export.c` | Writes typed scripts as C |
| `rt/tools/mg_rt_schema_md.c` | Writes the tables of the tag reference from the code |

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
| `third_party/` | SDL for the simulator, and libschrift and lodepng for `mg_bake` |

The earlier C++ implementation is on the `master` branch.
