# Runtime license audit

This note checks whether the runtime (`rt/`), its tests, and its examples can
move from GPL-3.0 to Apache-2.0. It's phase 1 of the relicensing: an audit
only. No license text or file header changes here.

In short, nothing in `rt/`, the runtime tests, or `examples/runtime` comes from
another project. The two outside components, TinyScript and Elk, were removed before
this audit. The runtime and its host tools build without `studio/`.

## What came from another project

| Item | Where | Origin and license | Apache-2.0 |
| --- | --- | --- | --- |
| TinyScript | `rt/ts`, removed in fb12c39 | A fork of [TinyScript](https://github.com/totalspectrum/tinyscript), copyright 2016–2021 Total Spectrum Software Inc., MIT | Not in the tree anymore. Older commits still carry it with its MIT notice, which is compatible. |
| Elk | `third_party/elk`, used through `rt/elk/mg_rt_elk.c`, both removed in 2b3feeb | The Elk JavaScript engine by Cesanta, AGPL-3.0 | It was a git submodule, so its source was never committed here. No runtime code comes from it, and the wrapper was written here. |
| Ubuntu font | `resources/fonts/Ubuntu-Regular.ttf` | Canonical, Ubuntu Font Licence 1.0 | The tests link a font that the build bakes from it into the build folder. Nothing baked is committed. The font keeps its own license, as `resources/fonts/README.md` says. |
| Test image | `resources/test_image.png` | In the repository since the first baseline commit, with no recorded source | Some runtime tests link an image baked from it. Core owns it: confirm its origin. |
| `mui_bake` | `tools/`, with `third_party/lodepng` (zlib) and `third_party/libschrift` (ISC, in the header of `schrift.c`) | Core's asset tool. The runtime tests use it only to bake the font and image. | zlib and ISC are compatible. libschrift has no separate license file. |
| SDL | `third_party/SDL`, used by `sim/rt_demo.c` | zlib | Compatible. Only the PC demo links it. |
| `arm-none-eabi-gcc` | Called by `tests/size_engine_m0.cmake` and `rt/tools/size_*.py` | GPL tools that run as programs | Running a compiler doesn't put its license on the output. |

## Code written here

Every source file in `rt/` was written in this repository, and the history
shows each one added from scratch:

- The XML parser, `rt/src/mui_xml.c`, added in 611a01e. It's a state machine
  written for the runtime and copies no other parser.
- The script compiler and VM, `rt/sc/`, added in 47994c8 as a new language
  (muis), before TinyScript was removed. They share no code with TinyScript.
- Three well-known algorithms, each written from its description and none
  copied from another project's code:
  - CRC-32, in `mui_sc_vm.c`, `mui_sc_compile.c`, and the bundle code.
  - FNV-1a, in `rt/src/mui_rt_bundle.c`.
  - The djb2 hash, in `mui_xml.c`.

  These algorithms are public and carry no license.
- The generated tables, `rt/src/mui_rt_schema.c` and
  `rt/src/mui_rt_target_tables.c`, are written here. The size numbers in
  `mui_rt_target_tables.c` were measured here.
- The test data (`tests/*.muis`, `tests/sc_export/*`) and the examples
  (`examples/runtime/*.screen`, `bundle.h`) were written here.

- The number formatting in `rt/sc/mui_sc_vm.c` is short digit loops written here.

A search of `rt/`, the runtime tests, and `examples/runtime` finds no
copyright line, license header, or "adapted from" note.

## What you need to build bundles

You need none of `studio/` to build the runtime or a bundle. No file in `rt/`
includes a Studio header, and no build rule names a Studio file. Some comments
name Studio as one tool that reads the runtime's tables.

| Tool or library | Sources | Used by |
| --- | --- | --- |
| Runtime library | `rt/src/*.c`, `rt/include/mui/*` | The firmware |
| Script engine | `rt/sc/mui_rt_sc.c`, `rt/sc/mui_sc_vm.c` | The firmware |
| `mui_screen`, the screen compiler | `rt/tools/mui_screen.c`, `mui_screen_write.c`, `rt/src/mui_xml.c`, `rt/src/mui_rt_target_tables.c` | You, on a computer |
| `mui_bundle_write` | `rt/tools/mui_bundle_write.c` (a library with `mui_bundle.h`) | Tools that write a bundle |
| `mui_sc_export`, the muis compiler | `rt/tools/mui_sc_export.c`, `rt/sc/mui_sc_compile.c`, `mui_sc_emit.c`, `mui_sc_xml.c`, `rt/src/mui_xml.c` | You, on a computer |
| `mui_board_api` | `rt/tools/mui_board_api.c`, `rt/sc/mui_sc_compile.c` | You, to make a board's C API |
| `mui_rt_schema_md` | `rt/tools/mui_rt_schema_md.c`, `rt/src/mui_rt_schema.c` | The docs check only |
| `size_matrix.py`, `size_breakdown.py` | `rt/tools/` | Measuring sizes, not needed to build |

The host tools need only the C standard library and the core headers in
`include/mui`. The Python tools need only the Python standard library and
`arm-none-eabi-gcc`.

## What the tools write into your project

The tools write files that become part of your firmware, so their license
matters:

- `mui_sc_export` writes `muis_scripts.h` and a C file of the compiled
  scripts. The header's comments describe the API, for example
  "Made from the scripts. Don't edit it."
- `mui_screen` writes a C array of the compiled screen, headed "A compiled
  screen, made by mui_screen."
- The screen and bundle formats hold your own screens, scripts, fonts, and
  images.

None of this output carries a copyright or license line today. The owner
decided that generated output is Apache-2.0: phase 2 adds one
`SPDX-License-Identifier: Apache-2.0` line to each generated header. See
[the licensing audit](LICENSING_AUDIT.md).

## Open items for core

- Confirm where `resources/test_image.png` came from, or replace it with an
  image made here.
- `docs/RUNTIME.md` still names `type="tinyscript"`, to say it's an error.
  That's a fact about the format, not copied code, so it can stay.
