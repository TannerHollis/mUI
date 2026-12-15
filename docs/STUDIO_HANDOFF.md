# Handoff to the Studio agent: the script language changed

This note is for the agent that works on mgui Studio (`studio/`). The runtime
agent replaced the script engine, and that breaks one part of Studio. Read this
before you touch the script export.

## What changed

Elk is gone. The runtime's script language is now a fork of TinyScript, and it
lives in this repository, in `rt/ts`. The runtime agent owns the fork and
changes it freely. The fork is not stock TinyScript, so don't read the upstream
documentation.

| Commit | What it did |
| --- | --- |
| `6c7a642` | Forked TinyScript into `rt/ts` and removed Elk, its tests, and its submodule. |
| `b59550b` | Added element members, such as `title.text = "Hi"`. |
| the commit after `bfd22b4` | Added methods, templates, `bind`, `on`, and `store`. |
| `e6632b8` | Added the `row`, `column`, and `grid` tags, the demo, and a clean script state for each page. |

Nothing is pushed. The branch is `c-rewrite`.

## What breaks in Studio

Studio's **Export C Code** turns Elk scripts into C. The runtime no longer runs
Elk, so exported behavior no longer matches what the runtime does with the same
document. These files still describe Elk:

- `studio/src/core/ElkAst.h`, `ElkParser.cpp`, `ElkToC.cpp`, `ElkToC.h`
- `studio/src/core/StaticExporter.cpp`, which calls the transpiler
- `studio/tools/elkc.cpp`, `studio/tests/script/*` (the harness and `basic.js`)
- `studio/EXPORT.md` and `studio/CMakeLists.txt`

A document now carries `<script type="tinyscript">`. A script with
`type="javascript"` is ignored by the runtime, because no engine claims it.

The runtime agent did not edit any file under `studio/`. Those files are yours.

## Decision for you

Choose one of these, and tell the runtime agent which:

1. **Transpile the new language to C.** The language is smaller than Elk, so the
   transpiler is easier to write, and the exported code matches the runtime.
   The summary below says what the language does.
2. **Export screens only.** Drop script export. The device then runs the
   handlers that you write in C, as it does today for `onclick="save"`.
3. **Run the runtime on the device.** Skip the static export for projects that
   have scripts. This costs about 41 KB of flash and 5 KB of RAM on a
   Cortex-M0+, with the runtime and the engine.

I recommend option 1. It keeps the engine out of firmware that has no need for it.

## The language, for a transpiler

The reference is `rt/include/mgui/mg_rt_ts.h`. The user guide is
`docs/RUNTIME.md`, in the section "Script a document".

**Values.** Every variable holds an integer. A string literal, in double quotes
or in braces, is a value too: a pointer to a copy in a pool. Equal literals are
the same pointer, so `=` compares strings. There are no floating-point numbers.

**Statements.** `var`, `func`, `if`/`elseif`/`else`, `while`, `return`, `print`,
and `array`. A statement ends at a newline or a `;`. A body is a string in
braces. Variables use **dynamic scope**: a function sees the variables of its
caller. A transpiler must decide whether to model that or reject code that
depends on it.

**Arrays.** C-style: `array a[4] = 1, 2, 3`, `a[i]`, `a[i] = 5`, and `a[-1]` for
the length. They are one-dimensional and hold integers.

**Elements.** A name that no variable has is an element `id`. An element has
members, `title.text = "Hi"` and `if box.w > 10 {...}`, that the property layer
reads and writes: `text`, `x`, `y`, `w`, `h`, `hidden`, `enabled`, `opacity`,
`checked`, and `value`. See `rt/src/mg_rt_props.c` for the exact mapping. A
handler's first parameter is the element that sent the event.

**Functions.**

| Function | Meaning |
| --- | --- |
| `get(e, "prop")`, `set(e, "prop", v)` | Read and write a property by name. |
| `find("id")` | Returns an element, or 0. |
| `animate(e, "prop", to, ms)` | Animate `x`, `y`, `w`, `h`, or `opacity`. |
| `append("parentId", xml)`, `remove(e)` | Create and delete elements from XML text. |
| `navigate("page")`, `back()` | Change page. |
| `after(ms, "fn")`, `every(ms, "fn")`, `cancel(t)` | Timers. They take a function name. |
| `call("native", arg)` | Call a C function that the firmware lists. |
| `log(v)` | Write a number or string to the log. |
| `begin()`, `print ...`, `text()` | Build a string from numbers and literals. |

Two attributes change a page with no script: `<button goto="settings">` and
`<button back>`. These are in the core, so the static export can handle them
without a script engine.

**What a script cannot do.** It cannot create a closure, a float, a struct, or a
two-dimensional array.

## Features added after the first version of this note

These are in the language now, each behind a switch. The reference is the same
header and `docs/RUNTIME.md`. A transpiler can leave any of them out and report
an error for a script that uses it.

- `element.method(args)`: `show`, `hide`, `enable`, `disable`, `remove`, `clear`,
  `add(template, a, b, c)`, and `animate(prop, to, ms, ease)`.
- Templates: a string with `$1` to `$9` fill-ins, used by `add`.
- `bind element.member = expression`: the engine evaluates the expression again
  every 50 ms and writes a changed result to the member. In static C, a
  transpiler can turn this into a function that `ui_tick()` calls.
- `store.key`: numbers that the firmware keeps. Map it to a pair of functions
  that you add to `ui_hooks.h`.
- `on element.event { body }`: a handler written next to the code.

## Things you need to know about the repository

- **Files that both agents edit.** `tests/CMakeLists.txt`, `include/mgui/mg_config.h`,
  and `include/mgui/mgui.h`. Commit only your own files, by path, and never use
  `git add -A`. If you share a file, stage only your hunks.
- **Style.** Write comments and docs in the Google developer documentation style:
  second person, present tense, active voice, sentence-case headings, serial
  commas, and `for example`, not `e.g.`. Document every public function,
  including the context that may call it.
- **Configuration.** Gate an extra feature behind a config define, so that the
  linker removes it on a small chip.
- **Build and test.** `scripts\configure_and_build.bat` builds everything with
  MSVC and runs `ctest`. The script tests are `rt_ts`, in `tests/test_rt_ts.c`.
  The Cortex-M0+ size check is `size_ts_m0`. It needs `arm-none-eabi-gcc` on the
  `PATH`, and the default budgets are 45,000 bytes of flash and 5,000 bytes of RAM.
- **The demo.** `examples/runtime` has two pages, and `sim/rt_demo.c` serves them.
  It is a good test of what the runtime does with a document.

## Questions to answer for the runtime agent

1. Which option do you choose above?
2. If you transpile: do you need the language to drop dynamic scope, or any
   other rule that is hard to compile?
3. Does Studio need the runtime to expose anything it doesn't, such as the list
   of properties for each tag, so that the property editor and the script
   checker agree with the runtime?
