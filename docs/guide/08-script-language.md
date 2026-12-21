# The script language

A screen made in Studio describes what the screen looks like. A script says what the screen does:
it reacts to a tap, keeps a bar in step with a slider, counts seconds, adds a row to a list, and asks
your firmware for a value. A script lets you change that behavior without writing C for each screen.

The script language of mUI is `muis`. It is typed and has the syntax of C. A compiler on your PC
turns the scripts into bytecode, which a small virtual machine (VM) runs on the device, or into
plain C, which needs no VM at all.

> **In this chapter:** You learn the following:
>
> - Where scripts live, and how they get from Studio to the device.
> - How a script reads elements, handles events, binds values, runs timers, adds copies of
>   templates, changes pages, and calls your C code.
> - How the VM keeps a faulty script from stopping the device.
> - What scripts cost, and which switch removes what.

## Know the source files

A project has three kinds of script source:

- **The root script**, which Studio keeps in `global.muis`: variables and functions that every
  screen sees.
- **The board file**, `board.muis`: declarations of the functions that your firmware provides and of
  the events that it raises.
- **The scripts of each screen**: `<script type="muis">` elements in the screen. A screen can
  have several, and they share one scope.

The following screen is `mUI-Studio/tests/muis/main.screen`, shortened by two buttons:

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
A script holds only variables, functions, structs, and `bind` statements at its top level. To run code
when a screen loads, define `void on_open(void)` in its script. `void on_close(void)` runs before
the screen goes away, but not when your C code unloads the screen itself. `on_open` runs after the
screen's variables are set and before its `bind` statements first run. Both belong only in a
screen's script: in the root script or a template's script, they are a build error. The snippet
`open-close.screen` counts visits this way.

## Compile and run

The compiler is `rt/sc/mui_sc_compile.c`. It is portable C that uses `malloc()`, and it runs on your
PC: inside mUI Studio, or in a tool that calls `mui_sc_compile()`. The device never compiles
anything.

1. The compiler takes the root script, the board file, the scripts of every screen and template,
   and a list of the elements of each one: `id`, tag, and screen number.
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

When a page loads, the runtime meets the `<script type="muis">` element and hands it to the VM.
The VM does nothing with it, because the code is in the image already.

> **Note:** In the runtime, scripts work only with a bundle, because `mui_rt_sc_start()` reads the
> image from the bundle and matches each page name to a screen number there.

## Use elements and their members

In a screen's script, each `id` of that screen is a name with the type of its tag: `status` above
is a `label *`, and `level` is a `slider *`. You reach a member with `->` or with `.`, which mean
the same here.

The compiler knows which tag has which member. `status->value` on a label is a compile error, not a
fault on the device. The members are `x`, `y`, `w`, `h`, `opacity`, `hidden`, `enabled`, `checked`,
`value`, `selected`, and `text`. The members `hidden`, `enabled`, and `checked` are `bool`, `text`
is a string, and the others are `int`. A `dialog` also has `choice`, which you can only read: the
number of the button that the user pressed, from 0, or -1 for Esc. It is -1 until a button is
pressed. Read it in the `onchoice` handler: an answered dialog deletes itself, so a read after that
stops the handler with an error, and so does a read of a dialog that isn't open.

The methods are these:

- `remove()` and `clear()` delete the element, or everything inside it.
- `animate("x", to, ms)` changes `x`, `y`, `w`, `h`, or `opacity` over time. An optional fourth
  argument names the easing: `"linear"`, `"in"`, `"out"` (the default), `"inout"`, `"overshoot"`, or
  `"bounce"`. The last two need `MUI_CFG_EASING_EXTRA`. Another name is a build error.
- `items("a|b|c")` sets the rows of a list box, a roller, or a combo box.
- `push(series, v)`, `set_point(series, i, v)`, and `point(series, i)` write and read the values of a
  chart.
- `focus()` gives the element the focus.
- `get("value")` and `set("value", n)` read and write a number member whose name is a text. The
  compiler can't check that name, and a member that the element lacks reads 0.

`millis()` returns the milliseconds since the scripts started, as `mui_rt_tick()` counts them.

A text needs care:

- A text that a script writes keeps at most 63 bytes. A read is limited only by the array that
  receives it.
- To put a number into a text, format it first, as the following lines do:

```c
char line[24];
format(line, "%d readings", count);
status->text = line;
```

The root script sees no screen, so it can't name an element. `find("id")` returns an `element *`
or `NULL` for the screen that shows now, and a cast such as `(slider *)find("level")` gives `NULL`
if the element lacks the member that sets a slider apart.

## Handle events

A handler is a function that an `onclick`, `onchange`, or `onsubmit` attribute names. It takes
nothing, or the element that sent the event:

```c
void on_more(void) { count += 1; }
void on_ok(button *self) { self->text = "Again"; }
```

A handler that takes the element works also for an element without an `id`. `event_source()`
returns the element where the event started, or `NULL` if that element has no `id`, and
`event_stop()` stops the event there.

A script can also attach a handler without an attribute. `e->on("click", f)` attaches `f` for
`"click"`, `"change"`, or `"submit"`, and `e->off("click")` detaches it. `f` takes nothing, or the
element. The snippet `attach.screen` shows it.

## Keep a member in step with `bind`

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

The VM doesn't track which values each binding reads. It runs all the bindings of the screen, up to
4 rounds in one tick, so keep the expressions cheap.

## Keep values with `static` and `persist`

Where a variable is declared decides how long it lives. The following table lists the cases:

| Declaration | Lives |
|---|---|
| A variable in the root script | As long as the VM |
| `int x` at the top of a screen's script | Starts again each time the screen loads |
| `static int x` in a screen's script, or in a function | As long as the VM |
| `persist int x` | Across power-off, through your `load` and `save` hooks |

You give `mui_rt_sc_start()` two hooks, `load` and `save`, which keep bytes under a 32-bit key. The
VM loads the values when it starts, and it saves a value after a call returns, only if the value
changed. The test `tests/test_sc.c` checks this with `persist int level = 5;`.

## Run code later with `every` and `after`

`every(ms, f)` calls a function again and again, and `after(ms, f)` calls it once. The handler is a
function name, and the compiler checks that it is a `void` function with no parameters. Both return
a timer, which `cancel()` takes:

```c
int ticks = 0;
int timer = 0;
void tick(void) { ticks += 1; if (ticks == 3) { cancel(timer); status.text = "ticked"; } }
void on_wait(void) { ticks = 0; timer = every(10, tick); }
```

Timers belong to the runtime, so the following rules hold:

- Time passes in `mui_rt_tick()`. Call it once per loop with the milliseconds since the last call.
- A timer fires at most once per call, and it doesn't catch up. Call `mui_rt_tick()` at least twice
  as often as your shortest timer period.
- At most `MUI_RT_TIMER_MAX` timers run at one time, 8 by default. The call returns 0 when no timer
  is free.
- Every timer stops when a new page loads, and when the last screen unloads.

## Add copies of templates

A template is a small screen with one element, such as a row of a list or a dialog. You design it
in Studio, and the bundle keeps it under its name. A script makes a copy of it with `template()`:

- `template("Row")` puts the copy on the current screen, at the position where you designed it.
- `template("Row", list)` puts the copy inside the element `list`.

The call returns a pointer of the template's type, here `Row *`, or `NULL` if it can't make the
copy. The following screen is the snippet `examples/runtime/snippets/rows.screen`, which the test
`rt_examples` compiles, loads, and checks. Its template `Row` is a button with the handler
`on_del`:

```screen
<mui>
  <button id="add" x="10" y="5" onclick="on_add">Add a row</button>
  <column id="list" x="10" y="30" w="140" h="80" gap="2"/>
  <script type="muis"><![CDATA[
    static int count = 0;
    void on_add(button *self) {
      char text[32];
      Row *r = template("Row", list);
      count += 1;
      format(text, "Row %d (tap to delete)", count);
      r->text = text;
    }
    void on_del(button *self) { self->remove(); }
  ]]></script>
</mui>
```

Each tap on **Add a row** adds a button to the column `list`, and a tap on a row removes it.

A copy has the members of its tag, and its named parts are members of the copy: if the template
`Popup` has a label with the id `title`, write `p->title->text = "Saved";`. `p->remove()` deletes
the copy. The following rules apply:

- A pointer to a copy lives only in a local variable or a parameter: not in an array, a struct
  field, or a `static` variable.
- A copy stays in the parent that it was made in. You can't move it to another parent.
- A template's own script holds functions only. There, the name of the template is the copy where
  the event started, so a handler can reach the parts of the copy that was tapped.
- The runtime numbers the copies from 1 to 4,095, and it names a part of copy `n` as `#n.id`.

Without a bundle, the firmware gives the runtime its templates with `mui_rt_set_templates()`.

## Change the page

`navigate("name")` and `back()` change the screen after the handler returns. They return `false`
if there is no screen to go to. For a button that only changes the page, write
`<button goto="settings">` or `<button back>` in the screen and no script.

## Call the firmware through the board interface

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

> **Try it:** [Script examples](../RUNTIME_EXAMPLES.md) has short examples, from a label and a
> button to templates and `persist`. Each one is a file in `examples/runtime/snippets`, and a test
> loads it and checks what the page says.

## Export the scripts as C

The same compiler can write the scripts as plain C, for a firmware with no VM and no image.
`mui_sc_emit_c()` writes `muis_scripts.h` and `muis_scripts.c`, and the tool `mui_sc_export` calls it.
The test `sc_export` runs one program in the VM and as exported C and checks that both print the
same. The exported C has no step limit. [The two outputs](10-two-outputs.md) explains when to use
it.

## How a script is kept from stopping the device

Scripts run in the main context, inside your calls to the loaders, to `mui_rt_tick()`, and to the
input functions. The VM starts no thread, and it can't call C that you didn't offer it. It ends a
faulty call and returns to your loop. The following table lists what it does:

| Fault | What happens |
|---|---|
| Division by zero | A trap. |
| Integer overflow | Wraps. |
| Array index out of range | A trap. |
| A missing or removed element | A trap. `find()` and `template()` return `NULL`. |
| A wrong member for the tag | A compile error. |
| A loop that never ends | A trap after `step_limit` instructions in one call, 1,000,000 by default. |
| Recursion too deep | A trap, at `MUI_SC_DEPTH` calls, 16 by default, or when the memory block is full. |
| A text that is too long | `strcpy`, `strcat`, and `format` cut the text and keep the final zero. |
| Damaged code | The image has a CRC, and the VM checks every jump and address. |

A trap stops the current call, sends the function name, the reason, and the source line to the log,
and leaves the VM ready for the next call. The screen keeps running, and variables that the call
already changed stay changed. Set the log function with `mui_rt_set_log()` to see it.

> **Important:** The checks protect against mistakes and damage. The design page says plainly that
> the bytecode checks aren't a security boundary against an image that someone wrote to attack the
> device. A `board` function is your C code, and nothing checks it.

## What scripts cost

Most optional work happens in the compiler on your PC, so the VM has few switches:

- `MUI_SC_FLOAT=0` removes the `float` type and the soft-float code from the VM, about 5 KB of flash
  on a Cortex-M0+ (5,140 B in the test firmware). Tell the compiler too, so that a script with a `float` fails on your PC: set
  `no_float` in `mui_sc_input_t`, or run `mui_sc_export --no-float`. A VM without `float` refuses an
  image that needs it: `mui_rt_sc_start()` returns `MUI_SC_E_FLOAT`.
- Link-time optimization (`-flto` on every file and on the link, or
  `CMAKE_INTERPROCEDURAL_OPTIMIZATION=ON`) saves about 6 KB on a Cortex-M0+ at `-Os` (5,688 B in the test firmware), with
  no feature lost. Keep interrupt handlers marked as used, because the optimizer removes what
  nothing calls. The tests build a Cortex-M0+ firmware this way but don't run it on a device.
- `MUI_SC_ASSETS=0` removes the `asset` functions.
- Five groups of the language are switches too, all on by default. Define one as 0 when you
  compile `mui_sc_vm.c` and `mui_rt_sc.c`:

  | Switch | Leaves out | Flash saved |
  | --- | --- | ---: |
  | `MUI_SC_STRINGS` | `print`, `format`, `parse_int()`, `strlen()`, `strcmp()`, `strcpy()`, `strcat()` | 1,680 B |
  | `MUI_SC_TEMPLATES` | `template()` and the copies of templates | 1,020 B |
  | `MUI_SC_ATTACH` | `e->on()` and `e->off()` | 324 B |
  | `MUI_SC_LISTS` | `e->items()` and the points of a chart | 212 B |
  | `MUI_SC_ARRAYS` | Indexing arrays and copying structs | 196 B |

  As with `float`, the image records what it needs, and a firmware that lacks a group refuses it:
  `mui_rt_sc_start()` returns `MUI_SC_E_FEATURE` and logs the switch. Pass the same choice to the
  compiler in the `without` field of `mui_sc_input_t`, and the first use is an error on your PC:
  "this firmware leaves this out".
- `MUI_SC_DEPTH` (16) and `MUI_SC_STACK` (48) set the depth of calls and the size of the value stack.
  The value stack is part of the `mui_sc_vm_t` structure, so its size is RAM that the VM always
  takes.
- The runtime switch `MUI_RT_TIMERS` and the core switch `MUI_CFG_ANIM` remove the host side of
  timers and of `animate`. A script that uses a removed feature traps.

A Cortex-M0+ test firmware with the core, the runtime, two tags, the VM, one screen, and 1 KB of
script memory links to 42,500 B of flash and 2,268 B of RAM, besides its memory blocks, at commit `2ee8ceb`. The RAM is about
1 KB less than at `6295bd8` because the script block now counts with the blocks. At commit `6295bd8`, with
the five groups and the asset calls off, it is 37,956 B, and 33,316 B without `float` too. With no
`float` and link-time optimization, it is 31,477 B and 3,164 B.
[Measure the size](12-build-test-extend.md#measure-the-size) has every variant. The size tests have
no budget yet, so they report and don't fail.

Script memory has costs that the source makes visible: every place in a script that reads a `text`
member takes 64 B of variable memory, and every `find` takes 32 B. The variables of all screens take
RAM all the time, not only those of the screen that shows.

The following points are not done or not tested:

- Nothing here has run on a physical board. The tests run on a PC.
- Scripts need a bundle in the runtime, and a compile step in mUI Studio or in a tool of your own.
  The repository has no stand-alone command that compiles scripts to an image: `mui_sc_export`
  writes C, and `mui_board_api` writes the board glue.
- The design page lists what the language leaves out: the preprocessor, `union`, `typedef`, `enum`,
  function pointers, `goto`, `unsigned`, `double`, `sizeof`, pointer arithmetic, and heap
  allocation. Arrays of arrays take two constant sizes at most.

## What to remember

- `muis` is compiled on your PC into an image that a VM runs from a bundle, or into plain C.
- The compiler checks names, members, and types, so most mistakes fail the build, not the device.
- `template()` adds a copy of a template designed in Studio, and the copy's parts are its members.
- A faulty script ends with a trap and a line in the log. The device keeps running.

Next, [Screens and bundles](09-screens-and-bundles.md) explains compiled screens,
the bundle that holds screens and scripts, and the scopes of the root script and the screen
scripts.
