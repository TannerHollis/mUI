# The script language

The markup of a screen describes what it looks like. A script says what the screen does: it reacts to a
tap, keeps a bar in step with a slider, counts seconds, adds a row to a list, and asks your firmware
for a value. A script lets you change that behavior without writing C for each screen.

The repository has two script languages, not one. They do the same jobs in different ways, and a
firmware links only one of them. This chapter explains both, with the same tasks in each, so that
you can choose.

> **In this chapter:** You learn the following:
>
> - What the two languages are, where each one runs, and how they relate.
> - How a script reads elements, handles events, binds values, runs timers, adds rows, changes
>   pages, and calls your C code, in each language.
> - How each language keeps a faulty script from stopping the device.
> - What each feature costs, and which switch removes it.
> - Which language to choose.

## Two languages, one runtime

The following table compares the two languages.

| | TinyScript | The typed language |
|---|---|---|
| Looks like | A small scripting language: `var`, `func`, no types | C: `int`, `float`, `struct`, `;` and braces |
| Source | A `<script type="tinyscript">` element in a screen | `.muis` files and `<script type="muis">` elements of a screen |
| Translated | On the device, from the source text, when the page loads | On your PC, by a compiler, into one image of bytecode |
| Runs in | An interpreter, `rt/ts/tinyscript.c` | A virtual machine (VM), `rt/sc/mui_sc_vm.c` |
| Binding to the runtime | `rt/ts/mui_rt_ts.c`, started with `mui_rt_ts_init()` | `rt/sc/mui_rt_sc.c`, started with `mui_rt_sc_start()` |
| Values | Integers, and string literals | `int`, `float`, `bool`, `char`, arrays, structs, pointers |
| Errors appear | When the script runs | When the compiler runs, for types and names |
| Calls into C | `call("name", argument)`: one string in, one number out | `board` functions with typed parameters |
| Keeps values | `store`, with your hooks | `static` and `persist` variables |
| Needs | Compiled screens from any source | A bundle, which holds the image |

The following figure shows where each language is translated.

![TinyScript source travels in the compiled screen and is interpreted on the device, and the typed language is compiled on a PC into an image that a VM runs or into plain C](figures/08-two-script-paths.svg "The two script paths")

The runtime itself knows no language. It has one slot for a script engine, which
`mui_rt_set_script_engine()` fills, and one dispatcher for handler names. Each language installs
itself in both. That has three effects:

- A firmware uses one of the two languages. Starting the second engine replaces the first.
- Both languages share the services of the runtime: the timers, the log, the pages, and the
  functions that read and write element properties by name. So a timer or a page change behaves the
  same in both.
- Each engine skips or refuses the other's scripts. The TinyScript engine ignores a script whose
  `type` isn't `tinyscript` or `ts`. The VM's engine accepts only the type `muis`, and it reports any
  other type as a failed script.

> **Key idea:** TinyScript is interpreted from source on the device. The typed language is compiled
> on your PC, and the device runs bytecode, or plain C with no engine at all.

The typed language is the newer one. Its design page,
[A typed script language and a screen bundle](../SCRIPT_LANGUAGE_DESIGN.md), proposes that it
replace TinyScript. Today both are in the repository, both have tests, and TinyScript builds by
default. Everything that this chapter presents as working was checked against the code and the
tests, not against that proposal.

## TinyScript: scripts inside the screen

### Start the engine

The engine builds by default. In your own build, compile `rt/ts/mui_rt_ts.c` and
`rt/ts/tinyscript.c`, and pass `-DMUI_RT_TS=OFF` to CMake to leave it out. Give the engine one
block of memory, as the following code from the [Runtime guide](../RUNTIME.md#build-the-engine)
shows:

```c
static char memory[2048];
int main(void)
{
    /* ... mui_init(), mui_rt_register() ... */
    mui_rt_ts_init(memory, sizeof memory);
    mui_rt_load_screen(mui_screen(), &page, page_size, &error);
}
```

The engine keeps all of its data in that block. The header says that 2 KB runs small pages and that
4 KB is comfortable. The engine also copies the text of each script to the heap for as long as the
page is loaded, because its functions point into that text.

### Write a first script

Put the code in a CDATA section, so that `<` and `&` need no escapes. The following screen is the
snippet `examples/runtime/snippets/label-button.screen`, which the test `rt_examples` compiles,
loads, and checks:

```screen
<mui>
  <label id="status" x="10" y="10">Ready</label>
  <button id="go" x="10" y="30" onclick="on_go">Start</button>
  <script type="tinyscript"><![CDATA[
    func on_go(who, event) {
      status.text = "Started"
      who.disable()
    }
  ]]></script>
</mui>
```

The basics of the language are these:

- A statement ends at a newline or a `;`. A comment starts with `#`.
- `var n = 0` declares a variable, and a variable holds an integer.
- A string literal is in double quotes or in braces. Braces nest and can hold quotes, so they suit
  screen markup.
- The comparison for equal is `=`, and for not equal it is `<>`.
- Statements outside every function run once, when the page loads.
- Variables use dynamic scope: a function sees the variables of its caller.

### Use elements and their members

A name that no variable has is looked up as an element `id`. An element is a value with members,
which you read and write with a dot:

```
title.text = "Hello"
if slider.value > 50 { warning.hidden = 0 }
box.x = box.x + 8
```

The members are `x`, `y`, `w`, `h`, `hidden`, `enabled`, `opacity`, `text`, `checked`, `value`, and
`selected`, each for the tags that have it. An element also has methods: `show()`, `hide()`,
`enable()`, `disable()`, `remove()`, `clear()`, `add()`, and `animate()`. For an element that the
script creates later, call `find("id")`, which returns 0 if there is none.

### Handle events

A handler is a function with two parameters: the element that sent the event, and the event
number. An `onclick`, `onchange`, or `onsubmit` attribute names it, as `onclick="on_go"` does
above.

The `on` statement attaches code from the script, with no attribute in the screen. The following
lines are from the [script language reference](../RUNTIME_LANGUAGE.md#methods-templates-bindings-handlers-and-the-store):

```
on toggle.change { panel.hidden = 1 - toggle.checked }
```

The events are `click`, `change`, and `submit`. The body gets the parameters `who` and `event`. An
`on` replaces the handler that the attribute names for that event.

### Keep a member in step with `bind`

A binding says that a member follows an expression. You write it once, and the engine evaluates it
again when something that it reads has changed. The following script is from the snippet
`slider-bind.screen`:

```
bind bar.value = level.value
bind percent.text = level.value
```

When the user drags the slider `level`, the progress bar and the label follow it. The engine tracks
which elements each binding reads, and it does the work in `mui_rt_tick()`. If your C code changes a
value that a binding reads, call `mui_rt_changed()` to tell the engine. The rules, and the limits on
bindings that feed each other, are in the
[script language reference](../RUNTIME_LANGUAGE.md#methods-templates-bindings-handlers-and-the-store).

### Keep numbers with `store`

A page change throws away every script variable, because each page starts with a clean script
state. The `store` keeps numbers that outlive a page. The following script is from the snippet
`store-counter.screen`:

```
var visits = store.visits + 1
store.visits = visits
shown.text = visits
```

The firmware provides the storage with `mui_rt_ts_set_store()`: a `get` and a `set` function, which
keep the numbers in RAM or in flash. A key that isn't there reads as 0, and
`store.get("count", 0)` gives another default. Without a store, the name `store` doesn't exist.

### Run code later with `every` and `after`

`every(ms, "function")` calls a function again and again, and `after(ms, "function")` calls it
once. Both take the name of the function as text and return a timer id, which `cancel()` takes.
The following script is from the snippet `timers.screen`:

```
var seconds = 0
func tick() {
  seconds = seconds + 1
  clock.text = seconds
}
every(1000, "tick")
```

Timers belong to the runtime, not to the language, so the following rules hold for both languages:

- Time passes in `mui_rt_tick()`. Call it once per loop with the milliseconds since the last call.
- A timer fires at most once per call, and it doesn't catch up. Call `mui_rt_tick()` at least twice
  as often as your shortest timer period.
- At most `MUI_RT_TIMER_MAX` timers run at one time, 8 by default. The call returns 0 when no timer
  is free.
- Every timer stops when a new page loads, and when the last screen unloads.

### Add rows from a template

The `add` method builds new elements from a template. In a template, `$1` to `$9` stand for the
arguments, and `$$` is a dollar sign. The following script is from the snippet `rows.screen`:

```
var row = {<button id="r$1" onclick="on_del">Row $1 (tap to delete)</button>}
var n = 0
func on_add(who, event) {
  n = n + 1
  list.add(row, n)
}
func on_del(who, event) {
  who.remove()
}
```

Each tap on the **Add a row** button adds a button to the column `list`, and a tap on a row removes
it. The device reads the new elements as screen markup, so every registered tag, attribute,
class, and handler works in them. `append("parentId", text)` does the same with text that the script built with
`begin()`, `print`, and `text()`.

### Change the page

`navigate("page")` shows another page after the handler returns, and `back()` returns to the
previous one. For a button that only changes the page, write `<button goto="settings">` or
`<button back>` in the screen and no script.

### Call into C

`call("name", argument)` runs a native function that the firmware registered. A native takes one
string and returns one number, and a number argument arrives as its text. The following code is
from the [script examples](../RUNTIME_EXAMPLES.md#call-your-c-code-with-call):

```c
static int32_t backlight(const char *arg)
{
    int32_t before = level;
    level = atoi(arg);
    return before;
}
static const mui_rt_native_t native_backlight = { "backlight", backlight };
```

The firmware passes a table of pointers to such objects to `mui_rt_set_natives()`. The script then
calls it:

```
var before = call("backlight", level.value)
```

Make each native a separate `const` object, so that the linker removes the ones that you don't
list.

> **Try it:** [Script examples](../RUNTIME_EXAMPLES.md) has eleven short examples, from a label and
> a button to templates and `store`. Each one is a file in `examples/runtime/snippets`, and a test
> loads it and checks what the page says.

## The typed language: scripts compiled to an image

### Know the source files

A project in the typed language has three kinds of source:

- **The root script**, which Studio keeps in `global.muis`: variables and functions that every
  screen sees.
- **The board file**, `board.muis`: declarations of the functions that your firmware provides and of
  the events that it raises.
- **The scripts of each screen**: `<script type="muis">` elements in the screen. A screen can
  have several, and they share one scope.

The following screen is `studio/tests/muis/main.screen`, shortened by two buttons:

```screen
<mui>
  <button id="go" x="10" y="10" w="80" h="30" text="Go" onclick="pressed"/>
  <label id="status" x="10" y="50">-</label>
  <slider id="level" x="10" y="90" w="100" h="20" min="0" max="100" value="5"/>
  <script type="muis"><![CDATA[
void pressed(button *who) {
    presses++;
    status->text = "pressed";
    level->value = level->value + presses;
    report(presses + total() + who->x + level->value);
}
void alarm_raised(int code) { status->text = "alarm"; report(code); }
]]></script>
</mui>
```

The names `presses` and `total()` come from the root script, and `report` and `alarm_raised` from
the board file of the same test:

```c
// global.muis
int presses;
int total() { return 100; }

// board.muis
board void report(int value);
event void alarm_raised(int code);
```

The syntax is C: statements end with `;`, blocks use braces, and comments are `//` and `/* */`.
A script holds only variables, functions, structs, and `bind` statements at its top level. There
are no loose statements that run when the page loads.

### Compile and run

The compiler is `rt/sc/mui_sc_compile.c`. It is portable C that uses `malloc()`, and it runs on your
PC: inside mUI Studio, or in a tool that calls `mui_sc_compile()`. The device never compiles
anything.

1. The compiler takes the root script, the board file, the scripts of every screen, and a list of
   the elements of each screen: `id`, tag, and screen number. `mui_sc_elements_from_xml()` makes
   that list from a screen's markup.
2. It reports the errors, each with a line, a column, and a length, or it writes one image of
   bytecode for the whole project.
3. A tool cuts the image with `mui_sc_part()` and puts the parts into the bundle: `main` for the
   root script and the tables, and `@` and the screen number for each screen.
   [Screens and bundles](09-screens-and-bundles.md) explains the bundle.
4. On the device, `mui_rt_sc_start()` finds the image in the bundle, checks it, and connects the VM
   to the runtime.

The following code starts the VM. It is from
[Run the scripts](../SCREEN_BUNDLE_DESIGN.md#run-the-scripts), and `tests/test_rt_sc.c` runs the
same calls:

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

In your build, compile `rt/sc/mui_rt_sc.c` and `rt/sc/mui_sc_vm.c`, and add `rt/sc` to the include
path. The VM allocates nothing. The one block that you give it holds the variables of the root
script and of every screen, and then the local variables of the functions that run.

When a page loads, the runtime meets the `<script type="muis">` element and hands it to the engine.
The engine does nothing with the text, because the code is in the image already.

> **Note:** In the runtime, the typed language works only with a bundle, because
> `mui_rt_sc_start()` reads the image from the bundle and matches each page name to a screen
> number there.

### Use elements and their members

In a screen's script, each `id` of that screen is a name with the type of its tag: `status` above
is a `label *`, and `level` is a `slider *`. You reach a member with `->` or with `.`, which mean
the same here.

The compiler knows which tag has which member. `status->value` on a label is a compile error, not a
fault on the device. The members are `x`, `y`, `w`, `h`, `opacity`, `hidden`, `enabled`, `checked`,
`value`, `selected`, and `text`. The members `hidden`, `enabled`, and `checked` are `bool`, `text`
is a string, and the others are `int`.

A text needs care:

- A text that a script reads or writes holds at most 63 bytes.
- To put a number into a text, format it first, as the following lines do:

```c
char line[24];
format(line, "%d readings", count);
status->text = line;
```

The root script sees no screen, so it can't name an element. `find("id")` returns an `element *`
or `NULL` for the screen that shows now, and a cast such as `(slider *)find("level")` gives `NULL`
if the element lacks the member that sets a slider apart.

### Handle events

A handler is a function that an `onclick`, `onchange`, or `onsubmit` attribute names. It takes
nothing, or the element that sent the event:

```c
void on_more(void) { count += 1; }
void on_ok(button *self) { self->text = "Again"; }
```

The typed language has no `on` statement. A handler that takes the element works only for an
element that has an `id`, because the VM refers to elements by `id`.

### Keep a member in step with `bind`

Write `bind` outside every function, in the script of a screen. The following lines are from
`tests/test_rt_sc.c`:

```c
int count = 1;
bind echo->text = level->value > 50 ? "high" : "low";
bind meter->value = level->value / 2 + count;
```

While the screen shows, the runtime runs the screen's bindings after a script runs and when the
user changes an element that a binding read. A binding writes its member only when the value of
its expression differs from the last one. If your C code changes an element, call
`mui_rt_changed()`.

This engine doesn't track which values each binding reads, as TinyScript does. It runs all the
bindings of the screen, up to 4 rounds in one tick, so keep the expressions cheap.

### Keep values with `static` and `persist`

Where a variable is declared decides how long it lives. The following table lists the cases:

| Declaration | Lives |
|---|---|
| A variable in the root script | As long as the VM |
| `int x` at the top of a screen's script | Starts again each time the screen loads |
| `static int x` in a screen's script, or in a function | As long as the VM |
| `persist int x` | Across power-off, through your `load` and `save` hooks |

A `persist` variable replaces the `store` of TinyScript. You give `mui_rt_sc_start()` two hooks,
`load` and `save`, which keep bytes under a 32-bit key. The VM loads the values when it starts, and
it saves a value after a call returns, only if the value changed. The test `tests/test_sc.c` checks
this with `persist int level = 5;`.

### Run code later with `every` and `after`

The calls have the same names as in TinyScript, but the handler is a function name, not a text,
and the compiler checks that it is a `void` function with no parameters:

```c
int ticks = 0;
int timer = 0;
void tick(void) { ticks += 1; if (ticks == 3) { cancel(timer); status.text = "ticked"; } }
void on_wait(void) { ticks = 0; timer = every(10, tick); }
```

The timers are the runtime's, so the rules of
[Run code later with `every` and `after`](#run-code-later-with-every-and-after) apply.

### Add rows with `add`

`e->add("...", values)` formats a text and appends it inside `e` as screen markup. The format is a literal,
and the compiler checks it against the values. The following line is from the
[design page](../SCRIPT_LANGUAGE_DESIGN.md#format-text-and-add-elements):

```c
list->add("<label id='row%d' text='%s'/>", count, name);
```

`e->append(text)` adds markup that you built yourself, `e->remove()` removes `e`, and `e->clear()`
removes everything inside it. `add` and `append` return `false` if the markup is wrong.

> **Limitation:** The text that `add` makes holds at most 255 bytes, and nothing escapes the
> values, so a value that holds a quote breaks the markup. `add` and `append` read markup on the device,
> so a firmware that uses them links the markup reader.

### Change the page

`navigate("name")` and `back()` change the screen after the handler returns. They return `false`
if there is no screen to go to. `goto` and `back` attributes in the screen work as they do with
TinyScript.

### Call the firmware through the board interface

The board file declares both directions with full types. The following lines are from
`tests/board.muis`:

```c
board int   adc_read(int channel);
board void  store_log(const int rows[]);
board void  serial_number(char out[]);

event void  temperature_changed(float celsius);
```

The tool `mui_board_api board.muis outdir` writes `board_api.h` and `board_api.c` from that file:

- For each `board` function, the header declares a C function that you write, such as
  `int32_t board_adc_read(int32_t channel)`. An array reaches C as a pointer and a length.
- For each `event`, it defines a function that you call from the main context, such as
  `board_raise_temperature_changed(vm, 21.0f)`. Get the VM from `mui_rt_sc_vm()`. The call returns
  `false` if no script has a function of that name, or if the function traps.
- `board_api_table` and `BOARD_API_COUNT` go into the configuration of `mui_rt_sc_start()`.

The image records the name and the types of every `board` function that the scripts use. If the
firmware's table lacks one, or has it with other types, `mui_rt_sc_start()` returns
`MUI_SC_E_BOARD`, and no script runs. A mismatch fails once, at the start, and not later in a call.

### Export the scripts as C

The same compiler can write the scripts as plain C, for a firmware with no VM and no image.
`mui_sc_emit_c()` writes `muis_scripts.h` and `muis_scripts.c`, and the tool `mui_sc_export` calls it.
The test `sc_export` runs one program in the VM and as exported C and checks that both print the
same. The exported C has no step limit. [The two outputs](10-three-outputs.md) explains when to use
it.

## How a script is kept from stopping the device

Both languages run in the main context, inside your calls to the loaders, to `mui_rt_tick()`, and
to the input functions. Neither starts a thread, and neither can call C that you didn't offer it.
Each one ends a faulty script and returns to your loop. The following table compares what they do:

| Fault | TinyScript | The typed language |
|---|---|---|
| Division by zero | The result is 0. | A trap. |
| Integer overflow | Wraps. | Wraps. |
| Array index out of range | An error ends the script. | A trap. |
| A missing or removed element | An error, written to the log. `find()` returns 0. | A trap. `find()` returns `NULL`. |
| A wrong member for the tag | An error when the script runs. | A compile error. |
| A loop that never ends | The error "stopped" after `TS_LOOP_LIMIT` laps of a `while`, 5,000 by default. | A trap after `step_limit` instructions in one call, 1,000,000 by default. |
| Recursion too deep | No limit is documented. | A trap, at `MUI_SC_DEPTH` calls, 16 by default, or when the memory block is full. |
| A text that is too long | `begin()` collects at most `MUI_RT_TS_TEXT` bytes, 96 by default. | `strcpy`, `strcat`, and `format` cut the text and keep the final zero. |
| Damaged code | Doesn't apply: the source is text. | The image has a CRC, and the VM checks every jump and address. |

A trap stops the current call, sends the function name, the reason, and the source line to the log,
and leaves the VM ready for the next call. The screen keeps running, and variables that the call
already changed stay changed. A TinyScript error does the same for the current script or handler,
and `mui_rt_ts_last_error()` returns its text. Set the log function with `mui_rt_set_log()` to see
both.

> **Important:** The checks protect against mistakes and damage. The design page says plainly that
> the bytecode checks aren't a security boundary against an image that someone wrote to attack the
> device. A `board` function and a native are your C code, and nothing checks them.

## What each feature costs

### TinyScript

Each optional feature of TinyScript has a switch. The
[script language reference](../RUNTIME_LANGUAGE.md#leave-out-what-you-dont-use) has the measured
table, which the following list sums up:

- `TS_METHODS=0` removes methods and templates and saves 932 B of flash.
- `TS_BIND=0` removes `bind` and saves 1,632 B of flash and 272 B of RAM.
- `TS_ON=0` removes `on` and saves 700 B of flash.
- `MUI_RT_TS_STORE=0` removes `store` and saves 252 B of flash.

Those savings were measured at an older commit, `1f2c541`. The whole test firmware, a Cortex-M0+
build with the core, the runtime, two tags, and the engine, measures 45,970 B of flash and 5,084 B
of RAM at commit `2af8105`. With the four switches and some optional features of the runtime off, it
measures 41,594 B and 4,788 B. The tests `size_ts_m0` and `size_ts_lean_m0` compile that firmware
and check both sizes against a budget.

The runtime switches matter too: `MUI_RT_TIMERS=0` removes the timers, `MUI_RT_PAGES=0` removes
navigation, and a firmware that never adds elements leaves out the markup reader.

### The typed language

The typed language has fewer switches, because the compiler does the optional work on your PC:

- `MUI_SC_FLOAT=0` removes the `float` type and the soft-float code from the VM.
- `MUI_SC_DEPTH` (16) and `MUI_SC_STACK` (48) set the depth of calls and the size of the value stack.
  The value stack is part of the `mui_sc_vm_t` structure, so its size is RAM that the VM always
  takes.
- The runtime switch `MUI_RT_TIMERS` and the core switch `MUI_CFG_ANIM` remove the host side of
  timers and of `animate`. A script that uses a removed
  feature traps.

The design page reports the VM, linked alone for a Cortex-M0+, at about 11.7 KB of flash with
`float` and about 6.7 KB without it, measured without the binding to elements.

> **Limitation:** No size test in this repository measures the VM or its binding to the runtime, so
> treat those two numbers as a report from the design page, not as a checked budget. Measure your
> own build before you plan flash around them.

Script memory has costs that the source makes visible: every place in a script that reads a `text`
member takes 64 B of variable memory, every `add` takes 256 B, and every `find` takes 32 B. The
variables of all screens take RAM all the time, not only those of the screen that shows.

## Choose a language

Choose TinyScript in the following cases:

- You want the script to travel inside the screen, with no compile step for the script. The
  device reads the source of a TinyScript script from the compiled screen.
- Your scripts are short glue: show, hide, count, bind.
- You want the engine whose flash and RAM this repository measures in a test.

Choose the typed language in the following cases:

- You want the compiler to find a wrong name, a wrong member, or a wrong type before the code
  reaches a device.
- You need `float`, structs, arrays of structs, or text handling.
- Your firmware has many functions for scripts, with more than one argument each.
- You want the same scripts to run as plain C with no engine, in a product that never changes its
  screens in the field.

The following points are not done or not tested, and they can decide the choice:

- Nothing here has run on a physical board. The tests run on a PC.
- The typed language needs a bundle in the runtime, and a compile step in mUI Studio or in a tool of
  your own. The repository has no stand-alone command that compiles scripts to an image:
  `mui_sc_export` writes C, and `mui_board_api` writes the board glue.
- The design page lists what the typed language leaves out: the preprocessor, `union`, `typedef`,
  `enum`, function pointers, `goto`, `unsigned`, `double`, `sizeof`, pointer arithmetic, and heap
  allocation. Arrays of arrays take two constant sizes at most.

## What to remember

- TinyScript is interpreted from the `<script type="tinyscript">` text on the device. The typed
  language is compiled on your PC into an image that a VM runs from a bundle, or into plain C.
- A firmware links one engine. Both use the same runtime services, so handlers, timers, pages, and
  `bind` exist in both, with different spelling.
- A faulty script ends with an error or a trap and a line in the log. The device keeps running.
- Each feature has a price. TinyScript has measured switches, and the typed language moves the work
  to the compiler.

Next, [Screens and bundles](09-screens-and-bundles.md) explains compiled screens,
the bundle that holds screens and scripts, and the scopes of the root script and the screen
scripts.
