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
| A switch, or what it needs | `tools/gen_features.py` |
| Another build option or its default | `include/mui/mui_config.h` |
| The format of a font or an image | `tools/mui_bake.c`, `src/mui_image.c`, and [Asset formats](../ASSETS.md) |
| A tag or an attribute | `rt/src/mui_rt_tags.c` or `rt/src/mui_rt_widgets.c`, and `rt/tools/mui_rt_schema.c` |
| A property that scripts read or write | `rt/src/mui_rt_props.c` |
| The typed script language | `rt/sc/mui_sc_compile.c`, and `rt/src/mui_sc_vm.c` if it needs a new instruction |
| What the C export writes | `mUI-Studio/src/core/StaticExporter.cpp` |
| The toolbox or the property groups of Studio | `mUI-Studio/src/core/Schema.cpp` |

## Public headers

The following table lists the headers that your firmware can include.

| File | What it has |
| --- | --- |
| `include/mui/mui.h` | The C interface of the core, with the rules of each function |
| `include/mui/mui.hpp` | The C++ wrapper |
| `include/mui/mui_config.h` | The pixel format, the limits, and other build options |
| `include/mui/mui_features.h` | The switch of every widget and feature. `mui_config.h` includes it. |
| `rt/include/mui/mui_rt.h` | The runtime: load a screen, register tags, handlers, pages, and timers |
| `rt/include/mui/mui_bundle.h` | The bundle: find a screen or an asset by its name |
| `rt/include/mui/mui_rt_assets.h` | Data assets that scripts and firmware read by name |
| `rt/include/mui/mui_rt_sc.h` | The engine for compiled, typed scripts |
| `rt/include/mui/mui_xml.h` | The markup reader that the screen compiler on your PC uses |
| `rt/include/mui/mui_rt_schema.h`, `rt/include/mui/mui_rt_lang.h` | Tables that describe the tags and the script language, for tools such as Studio |

## The core

The files in `src` make up the core.

| File | Lines | What it does |
| --- | ---: | --- |
| `mui_obj.c` | 978 | The object tree, the styles, the drawing order, input, and focus |
| `mui_image.c` | 975 | Baked images and fonts, text, and the font cache |
| `mui_2d.c` | 361 | The pixel formats, fills, copies, blends, and the accelerator hooks |
| `mui_draw.c` | 314 | Shapes: rounded boxes, borders, gradients, shadows, and lines |
| `mui_display.c` | 268 | Changed areas, bands, and the refresh |
| `mui_arc.c` | 184 | Rings and arcs |
| `mui_asset.c` | 192 | Assets in memory, and reads from external storage |
| `mui_anim.c` | 173 | The animator and its curves |
| `mui_mem.c` | 153 | `mui_begin()`, and the memory for the widgets |
| `mui_widget.c` | 149 | Input, frames, and typed text that several widgets share |
| `mui_kinetic.c` | 126 | Flick scrolling, and the bounce at the ends |
| `mui_scan.c` | 108 | Lines on request, for video output |
| `mui_sys.c` | 103 | Allocation, the clock, errors, and a square root |
| `mui_internal.h` | | What these files share |
| `widgets/*.c` | 2,797 | One file for each widget, named after it |

## The runtime

The following table lists the files of the runtime, in `rt`.

| File | Lines | What it does |
| --- | ---: | --- |
| `src/mui_rt.c` | 965 | Builds widgets from a compiled screen, applies styles, and owns the memory of a screen |
| `src/mui_rt_begin.c` | 67 | `mui_rt_begin()` |
| `src/mui_rt_tags.c` | 343 | One object for each tag, except those in `mui_rt_widgets.c` |
| `src/mui_rt_widgets.c` | 300 | The tags of the lists, the scroll view, and other larger widgets |
| `src/mui_rt_tag_list.c` | 88 | The tag of each widget in the build. A tool writes it. |
| `src/mui_rt_nav.c` | 148 | Pages: named screens that replace each other |
| `src/mui_rt_bundle.c` | 148 | Reads a bundle |
| `src/mui_rt_assets.c` | 55 | Finds and reads data assets |
| `src/mui_rt_props.c` | 120 | Reads and writes properties by name, for the script engines |
| `src/mui_rt_script.c` | 114 | Timers, C functions for scripts, and the log |
| `src/mui_rt_sc.c` | 517 | Connects the virtual machine to the runtime |
| `src/mui_sc_vm.c` | 1,022 | The virtual machine that runs the bytecode on the device |
| `src/mui_rt_target.c` | 54 | What the firmware includes, for the checks when a screen loads |

The following files run only on your PC. They compile screens and scripts.

| File | Lines | What it does |
| --- | ---: | --- |
| `sc/mui_sc_compile.c` | 3,204 | The compiler of `muis`, from source to bytecode |
| `sc/mui_sc_emit.c` | 885 | Writes the bytecode as C |
| `sc/mui_sc_xml.c` | 86 | Lists the elements of a screen for the compiler |
| `tools/mui_screen_write.c` | 1,085 | Compiles a screen |
| `tools/mui_xml.c` | 307 | The markup reader |
| `tools/mui_rt_schema.c` | 123 | The table of tags and attributes |
| `tools/mui_rt_lang.c` | 106 | The table of the script language |
| `tools/mui_rt_target_tables.c` | 137 | The table of switches, with what each one costs |

## Tools

The following tools run on your PC.

| File | What it does |
| --- | --- |
| `tools/mui_bake.c` | Converts fonts and images, and packs them into one file for a flash chip |
| `tools/gen_features.py` | Writes the switches and their tables from one table |
| `rt/tools/mui_screen.c` | Compiles a screen, and writes a configuration file from screens |
| `rt/tools/mui_bundle_uses.c` | Finds what screens, scripts, and bundles use, for that file |
| `rt/tools/mui_bundle_write.c` | Writes a bundle |
| `rt/tools/mui_board_api.c` | Writes the C that joins board declarations to your firmware |
| `rt/tools/mui_sc_export.c` | Writes typed scripts as C |
| `rt/tools/mui_rt_schema_md.c` | Writes the tables of the tag reference from the code |

## Studio

The editor is in [its own repository](https://github.com/TannerHollis/mUI-Studio). [Where the code is](https://github.com/TannerHollis/mUI-Studio/blob/main/docs/HOW_STUDIO_WORKS.md#where-the-code-is) lists its files.

## Tests, examples, and the rest

The following table lists the remaining folders.

| Path | What it holds |
| --- | --- |
| `tests/` | Tests, fuzzers, checksums of reference scenes, and size checks |
| `tests/compare/` | The comparison of the drawing with an older version of the library |
| `sim/main.cpp`, `sim/rt_demo.c` | The simulator and the runtime demo |
| `examples/baremetal/` | A build for an Arm Cortex-M |
| `examples/runtime/` | The pages of the runtime demo, and the snippets of the script examples |
| `docs/guide/examples/` | The programs of this guide |
| `resources/` | The font and the images of the simulator and the tests |
| `third_party/` | SDL for the simulator, and libschrift and lodepng for `mui_bake` |
