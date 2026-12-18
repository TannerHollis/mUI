# Licensing audit

Status: phase 1, an audit and a plan. It changes no license, header, or file, and it creates,
publishes, and pushes nothing. Creating the Studio repository, changing the public `LICENSE`, and
pushing each need the owner's explicit OK at that time. Nothing here is legal advice: the points
marked **Lawyer** need one before phase 2.

The owner has decided the following:

- This repository keeps the core library and the runtime, with their tools, examples, tests, docs,
  and guide, under Apache-2.0, so companies can use them in products.
- mUI Studio moves to a repository of its own and stays under GPL-3.0.
- Everything that Studio writes into your project is Apache-2.0.
- Docs follow their code. The guide stays Apache-2.0, including its chapters about Studio, which are
  the owner's own text. Studio's own docs move with Studio and stay GPL-3.0.

The runtime's details are in [the runtime license audit](RUNTIME_LICENSE_AUDIT.md), and Studio's in
`studio/docs/LICENSE_AUDIT.md`.

## Licenses today and planned

Today, one `LICENSE` file at the root puts the whole repository under GPL-3.0, and the README says
so. No first-party file has an SPDX or license header.

| Area | Paths | Today | Planned |
| --- | --- | --- | --- |
| Core library | `include/`, `src/` | GPL-3.0 | Apache-2.0 |
| Runtime and script engine | `rt/include/`, `rt/src/`, `rt/sc/` | GPL-3.0 | Apache-2.0 |
| Runtime tools: `mui_screen`, `mui_sc_export`, `mui_bundle_write`, `mui_board_api` | `rt/tools/`, `rt/sc/` | GPL-3.0 | Apache-2.0, because you build bundles and C with them |
| Asset baker | `tools/` | GPL-3.0 | Apache-2.0 |
| Simulator, examples, tests, build files | `sim/`, `examples/`, `tests/`, `CMakeLists.txt`, `CMakePresets.json`, `scripts/` | GPL-3.0 | Apache-2.0 |
| README, docs, and the guide | `README.md`, `docs/` | GPL-3.0 | Apache-2.0 |
| Studio and its docs | `studio/` | GPL-3.0 | GPL-3.0, in its own repository |
| Studio's output templates | String literals in `studio/src/core/` | GPL-3.0 | Apache-2.0, in a `templates/` folder (see [Templates](#where-the-templates-live)) |
| Test image | `resources/test_image.png`, drawn by `tools/make_test_image.py` | GPL-3.0 | Apache-2.0 |
| Checkbox animation frames | `resources/animations/checkbox/` | GPL-3.0 | Remove: see [Images and icons](#images-and-icons) |
| Fonts | `resources/fonts/` | Ubuntu Font Licence 1.0, SIL OFL 1.1 | Unchanged |
| Third-party code | `third_party/` | Its own | Unchanged |

## Third-party code

| Component | Used by | License | Works with Apache-2.0 |
| --- | --- | --- | --- |
| SDL 2 | `third_party/SDL`, the simulators | zlib | Yes. SDL's `src/hidapi` offers a choice of licenses, GPL-3.0 among them. SDL's own license takes BSD, and the simulators don't use hidapi. |
| LodePNG 20230410 | `third_party/lodepng`, `mui_bake` | zlib | Yes |
| libschrift | `third_party/libschrift`, `mui_bake` | ISC, only in the header of `schrift.c` | Yes. Phase 2 adds a `LICENSE` file. |
| Ubuntu Regular | `resources/fonts`, tests and Studio | Ubuntu Font Licence 1.0 | Yes, as a separate file |
| FiraGO Regular | `resources/fonts` | SIL OFL 1.1 | Yes, as a separate file |
| Qt 6.5 or later | Studio, linked dynamically from your own install | LGPL-3.0 or GPL | Doesn't apply: only Studio uses it |

No first-party code was copied or adapted. `mui_xml.c` and the `muis` compiler and VM were written
here. CRC-32, FNV-1a, and djb2 were written from their published descriptions. Studio found no copied
code, and its SVG icons have no recorded source. **Owner to confirm the icons.**

**Removed code that is still in the public history:**

- Elk (AGPL) and MicroPython (MIT) were git submodules, removed in `2b3feeb` and `51a63b7`.
- TinyScript (MIT) was forked into `rt/ts` and removed in `fb12c39`. No file of it remains, and the
  `muis` engine (`47994c8`) shares no code with it.
- Mini-XML (Apache-2.0) was vendored in the C++ baseline and removed in the C rewrite, `7e59881`.
- Consolas was removed from the history entirely.

Old commits keep the license they were published under.

### Images and icons

| Files | How they were made | Plan |
| --- | --- | --- |
| `resources/test_image.png` | Until `827f62c` it had no recorded source. Since then, `tools/make_test_image.py` draws it from math alone, with no random numbers and no outside asset. | Apache-2.0, with the script |
| `resources/animations/checkbox/`, 10 PNG frames | Drawn by hand, a checkbox and a green check in strokes, in the C++ version before the first commit here (`1f20fdb`). No source is recorded, and nothing in the build, the tests, Studio, or the docs uses them. | Remove them before the relicensing |
| Studio's icons, 63 SVG files in `studio/resources/icons/` and `icon/` | Written as SVG text in Studio's commits (`def5615`, `563ddbe`, `f7116d4`): rectangles and paths on a 16-pixel grid, with no outside set recorded. `studio/tools/mkicon.cpp` makes the program icon from them. | GPL-3.0 with Studio. **Owner to confirm** that none were copied from an icon set. If unsure, redraw them, or replace them with a set under a permissive license. |

### The right to relicense

TannerHollis is the only human author of every commit. 421 commits carry `Co-Authored-By` lines for
Claude models, which wrote much of the code under the owner's direction. There are no outside
contributors and no contributor agreements, so no one else's consent is needed.

**Lawyer:** confirm how the copyright stands in code written with an AI assistant, and that the owner
can relicense it.

## Dependency direction

Apache-2.0 code must not need GPL-3.0 code, and it doesn't:

- Nothing in `include/`, `src/`, `rt/`, `tools/`, `sim/`, `examples/`, or `tests/` includes, links,
  or reads a file in `studio/`. The root `CMakeLists.txt` never adds `studio/`. The only mentions are
  comments, such as `rt/sc/mui_sc_emit.c:795` and `tests/CMakeLists.txt:421`.
- Building bundles needs only the C library, `include/mui`, and Python's standard library.
- The README, docs, and guide reach into `studio/` only through 26 Markdown links and the guide's screenshots. The PDF includes
  the screenshots. [Studio's docs](#studios-docs-and-the-guides-links) says how they move.

Studio needs the core and the runtime. That direction is fine: Apache-2.0 code can be combined into a
GPL-3.0 program. Studio compiles from the source tree today:

- `src/`, `rt/src/`, `rt/sc/`, `rt/tools/mui_bundle_write.c`, and `rt/tools/mui_screen_write.c`, in
  several builds with different `MUI_CFG_*` values, such as an RGB565 canvas library and the export
  test libraries.
- The include folders `include/`, `rt/include/`, `rt/tools/`, and `rt/sc/`.
- `tools/mui_bake.c`, `tools/lodepng_c.c`, LodePNG, and libschrift, built as `studio_bake`.
- `resources/fonts/Ubuntu-Regular.ttf` and `resources/test_image.png`, in tests.
- The schema and target tables, through functions such as `mui_rt_schema_at()` and
  `mui_rt_target_presets()`.

No file sits in the wrong tree.

## What the runtime tools write

The runtime's tools also write into your project. `mui_sc_export` writes `muis_scripts.h` and a C
file with the scripts' bytecode, texts, and tables, and `mui_screen` writes a C array of a compiled
screen. Their header comments come from `rt/sc/mui_sc_emit.c` and `rt/tools/mui_screen.c`. The
`.screen` and bundle files hold only your own content. None of this states a license today. Like
Studio's output, phase 2 starts each generated file with `SPDX-License-Identifier: Apache-2.0`, so
one rule covers everything that any mUI tool writes.

## The split

### How Studio takes the core and the runtime

Studio compiles the library several times with different configuration macros, so an installed,
prebuilt package can't give it what it needs. It needs the sources and a CMake function that builds
a configured library from them.

| | Git submodule | CMake `FetchContent` | `find_package` of an installed package |
| --- | --- | --- | --- |
| How | `extern/mui` at a pinned commit | `FetchContent_Declare(mui GIT_TAG v…)` in `CMakeLists.txt` | `find_package(mUI CONFIG)` with a `mUIConfig.cmake` |
| Several configurations | Yes, from the sources | Yes, from the sources | No, unless the package installs the sources and the function too |
| Local work on both | Commit in the submodule, then bump it | `-DFETCHCONTENT_SOURCE_DIR_MUI=<path>` points at a local checkout | Reinstall after each change |
| `build.bat` and `build.sh` | Add `git submodule update --init` | No change. CMake fetches on the first configure. | Add an install step on both systems |
| Offline builds | Yes, after the first clone | Needs the override or a filled cache | Yes |

**Recommendation:** `FetchContent`, pinned to a tag of this repository, with
`FETCHCONTENT_SOURCE_DIR_MUI` for a local checkout. It keeps both build scripts as they are. Studio's
`MUI_ROOT` becomes the fetched source folder.

### What this repository exports

- A CMake entry point that adds no tests or simulators when it isn't the top project:
  `mui_add_library(name format)` (which exists today), and targets or source lists for the runtime,
  the script compiler and VM, `mui_bundle_write`, and `mui_screen_write`.
- The headers in `include/`, `rt/include/`, `rt/tools/`, and `rt/sc/`.
- The host tools as targets: `mui_bake`, `mui_screen`, and `mui_sc_export`.
- The schema and target tables. They're compiled into the runtime, so they come with it.
- The data files that Studio's tests use: `resources/fonts/Ubuntu-Regular.ttf` and
  `resources/test_image.png`.
- Release tags, so Studio can pin a version.

### Carrying over Studio's history

Work only in a scratch clone, never in this checkout:

1. Clone this repository into a scratch folder.
2. Extract `studio/` with its history, keeping authors, dates, and messages. `git filter-repo
   --subdirectory-filter studio` does this, and so does `git subtree split --prefix=studio`, which
   comes with Git. `git filter-repo` isn't installed here, so ask before you install it.
3. Check the result: the commit count, authors, and dates of `studio/` match `git log -- studio/`
   here.
4. Build and test the extracted Studio against this repository with `FetchContent`.

Commits that changed `studio/` together with the core keep only their Studio part. Their messages
stay as they were.

### Where the templates live

Studio's output code is Apache-2.0, so it moves out of the GPL-3.0 source into files of its own:

- A `templates/` folder in the Studio repository, with its own `LICENSE` (Apache-2.0) and an SPDX line
  in each file.
- It holds today's string literals: `config.h`, `ui.h`, `ui.c`, `ui_hooks.h`, `ui_port.h`,
  `ui_port.c`, the script glue, the allocator code, the bundle files, `ui_storage.c`, and the script
  starters.
- Studio embeds them as Qt resources and fills in the project's values.
- Every generated file starts with `SPDX-License-Identifier: Apache-2.0`.

The alternative is to keep the templates in this repository, beside `rt/sc/mui_sc_emit.c`, which is
already Apache-2.0. That makes the output's license plain, but it ties Studio's releases to this
repository's. **Recommendation:** the `templates/` folder in Studio's repository.

### Studio's docs and the guide's links

- `studio/docs/`, `studio/EXPORT.md`, and the Studio screenshots move with Studio under GPL-3.0.
- The guide keeps its own copies of the screenshots it shows, in `docs/guide/images/`, under
  Apache-2.0. The owner made them, so the owner can license the copies.
- The 26 links into `studio/` become links to the new repository at a tag. The link checker skips
  external links, so a test of those links moves to a manual check.

### Order of operations

1. **Here, no OK needed:** add the export (the CMake entry point and release tag), copy the guide's
   screenshots, and add the templates folder design. Commit locally.
2. **Scratch clone, no OK needed:** extract `studio/`, move the templates into `templates/`, switch
   to `FetchContent`, and run Studio's tests on Windows and Linux.
3. **Owner's OK:** create the Studio repository on GitHub and push the extracted history.
4. **Here:** remove `studio/`, change the guide's links, add the license files and SPDX lines, and
   update the README.
5. **Owner's OK:** push this repository with the new `LICENSE`.

### Rollback

- Before step 3, everything is local: delete the scratch clone and reset the local commits.
- Tag this repository before step 4, for example `pre-split`. Removing `studio/` is one commit, which
  `git revert` brings back.
- After step 3, an unwanted Studio repository can be archived or deleted, and this repository is
  untouched until step 5.
- After step 5, published versions stay as they are. A mistake is fixed with a new commit, not by
  rewriting history.

## Phase 2 checklist

- [ ] Replace the root `LICENSE` with Apache-2.0, and add a `NOTICE` that names the project and the
      third-party code.
- [ ] Add `third_party/libschrift/LICENSE`.
- [ ] Put an `SPDX-License-Identifier` line in every first-party source, header, CMake file, script,
      and generated file.
- [ ] Rewrite the README's License section: Apache-2.0, the fonts and third-party code, and where
      Studio lives.
- [ ] Add a license page to the guide.
- [ ] In Studio's repository: `LICENSE` (GPL-3.0), `templates/LICENSE` (Apache-2.0), and an About box
      with the license, the version, Qt's LGPL notice, and the Apache-2.0 notice of the core and the
      runtime. The About box today has the name and two lines of text.
- [ ] Decide on a DCO (`Signed-off-by`) or a CLA for future contributors, so the owner can relicense
      later. **Lawyer:** which one.
- [ ] Say in the README that versions published under GPL-3.0 stay GPL-3.0 for anyone who has them,
      and that Apache-2.0 applies from the relicensing commit on. **Lawyer:** the wording.
- [ ] Remove `resources/animations/`.
- [ ] Confirm the origin of Studio's icons, or redraw them.

## Not checked

- No first-party source was compared with outside projects, beyond the commit history and the
  history of `third_party/`.
- The extraction and the `FetchContent` build weren't tried. Step 2 tries them.
