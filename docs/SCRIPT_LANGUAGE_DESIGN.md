# A typed script language and a screen bundle

**Status: the compiler and the VM are being built, and the rest is a
proposal.** The open questions at the end need your decision. Until then, the
recommendations are working assumptions.

## What is built

The compiler and the VM are in `rt/sc`. The public header `rt/sc/mui_sc.h` has
both APIs. Neither one depends on the rest of the runtime or on XML, and
TinyScript still works as before.

| Built | Not built yet |
|---|---|
| `int`, `float`, `bool`, `char`, `struct`, pointers | |
| One-dimensional arrays: fixed, parameters with `len()`, and local arrays sized at run time. Arrays of arrays with two constant sizes | Arrays of arrays with three or more sizes, sized at run time, or in a struct |
| String literals, `strlen`, `strcmp`, `strcpy`, `strcat`, `format`, `parse_int` | |
| Functions, `if`, `switch`, `while`, `for`, `do`, `break`, `continue`, `return`, `?:` | |
| `static`, `persist`, `const` | |
| `board` functions, matched by name and signature when the image loads, and `mui_board_api`, which writes the C for them | |
| `print()`, and a check of functions against `event` declarations | |
| All errors of a source, with line, column, and length, and `mui_sc_symbols()` for editor completion | |
| The C export, `mui_sc_emit_c()`, which translates the bytecode, so it behaves as the VM does but has no step limit | |
| Element members by `id`, and handlers that take the element | |
| Timers, navigation, `find()`, element casts, `NULL`, the element methods, and `bind` | |

The VM, linked alone for a Cortex-M0+ (GCC 13, `-Os`, `newlib-nano`), adds
about 11.7 KB of flash with `float`, soft-float code included, and about
6.7 KB with `MUI_SC_FLOAT=0`. That is measured without the binding to elements,
which is still to come, so the estimate of 8 to 12 KB below is likely too low
when `float` is on. The VM allocates nothing. You give it one block for the
variables, and the `mui_sc_vm_t` itself takes 328 B.

This page proposes two changes to the runtime:

- A typed, C-like script language that replaces TinyScript.
- A *screen bundle* that holds every screen of a project and that the runtime
  reads from any storage, with no filesystem.

The two changes don't depend on each other. You can build the bundle first.

## Summary of the recommendation

| Topic | Recommendation |
|---|---|
| Execution | A host tool compiles to bytecode, and a small VM on the device runs it. The same compiler front end writes the C export. |
| Board interface | One declaration file. A tool generates the C header and glue from it. |
| Persistence | `static` keeps its C meaning. `persist` adds power-off storage. |
| Screens | A bundle with a screen table, read through `mui_asset_read()`. |
| Layout format | Keep XML as the source that you and Studio edit. Compile it into the bundle later, as an option. |

### Elements today

The compiler doesn't read XML. You give it a list of `{id, tag, screen}`, which
`mui_sc_elements_from_xml()` in `rt/sc/mui_sc_xml.h` makes for one screen.

- A screen's scripts use its ids as names. The root script can't, and gets
  elements as parameters.
- The members are `x`, `y`, `w`, `h`, `hidden`, `enabled`, `opacity`,
  `checked`, `value`, `selected`, and `text`. A wrong member for the tag is a
  compile error. `.` and `->` are the same.
- A text that a script reads or writes holds at most 63 bytes. Each place that
  reads one takes 64 B of variable memory.
- A handler takes nothing, or the element: `void on_ok(button *self)`. You
  can't keep an element in a variable.
- The runtime binding, `mui_rt_sc.h`, gives the VM the elements of the current
  screen and calls the handlers. See
  [Run the scripts](SCREEN_BUNDLE_DESIGN.md#run-the-scripts).

### Timers, navigation, and elements

| Call | Result |
|---|---|
| `after(ms, f)`, `every(ms, f)` | Runs `void f(void)` once, or again and again. Returns the timer as an `int`, or 0 if no timer is free. The name of `f` holds at most 23 bytes. |
| `cancel(timer)` | `true` if the timer was running. |
| `navigate("name")`, `back()` | Changes the screen after the handler returns. `false` if there is no screen to go to. |
| `find("id")` | The element, or `NULL`. The `id` holds at most 31 bytes. |
| `e->append(xml)` | Adds elements inside `e`. `false` if the XML is wrong. It needs `MUI_RT_XML`. |
| `e->remove()`, `e->clear()` | Removes `e`, or everything inside `e`. |
| `e->animate("x", to, ms)` | Changes a member over time. |
| `event_source()` | The element where the current click or change started, or `NULL` if it has no `id`, or if a timer or the firmware called you. |
| `event_stop()` | Keeps the current click from going to the parents. |

An element can be compared only with `NULL`. A cast such as `(slider *)e` gives
`NULL` if `e` doesn't have the member that sets a slider apart, `value`. So the
cast doesn't tell a slider from a progress bar.

The result of `find()` stays valid until the same `find()` in the source runs
again. In the runtime, a page change stops every timer, including the timers
that the root script started. Start a timer again on the page that needs it.

In the C export, these calls go to one function that you write,
`muis_system()`. The header lists what it receives.

### Format text and add elements

`format(dst, "...", values)` writes into the `char` array `dst`, and cuts the
text to fit. The format is a literal, which the compiler checks against the
values:

| In the format | Value |
|---|---|
| `%d`, `%03d` | An `int`, with zeros in front up to the width. |
| `%f`, `%.2f` | A `float`: up to 3 decimals, or the count that you give, up to 6. |
| `%s` | A string. |
| `%c` | A `char`. |
| `%%` | A percent sign. |

Don't use `dst` as one of its own values, because `format` empties it first.

`e->add("...", values)` formats in the same way, and appends the result inside
`e` as XML. This is how you add rows:

```c
list->add("<label id='row%d' text='%s'/>", count, name);
```

The text holds at most 255 bytes. If it doesn't fit, or a value breaks the XML,
`add` returns `false`. Nothing escapes the values.

### Keep a member up to date with `bind`

Write `bind` outside every function, in the script of a screen:

```c
bind meter->value = level->value / 2 + offset;
bind status->text = online ? "Online" : "Offline";
```

While the screen is shown, the runtime runs its bindings after a script runs and
when the user changes an element that a binding read. A binding writes only when
its value changes, so your own write to the member stays until then. If your C
code changes an element, call `mui_rt_changed()`. Bindings that feed each other
get 4 rounds in one tick.

The design doesn't track which values each binding reads. It runs all of them,
so keep the expressions cheap. In the C export, call `muis_bind()`.

### Structs and pointers, as built

A struct holds numbers, `bool`, `char`, one-dimensional arrays of them, and
other structs that are declared before it. `=` copies a whole struct. A struct
starts as zeros: there are no initializer lists, and a function doesn't take or
return one by value. Pass a pointer, or a `const` array.

A pointer lives only in a local variable or a parameter, and a function doesn't
return one. So a pointer can't outlive what it points at, and the compiler
needs no further rule. This is narrower than [Pointers](#pointers) below. There
is no `[]` on a pointer. A `NULL` pointer traps when you use it.

An element can be kept in a local variable too: `label *s = status;`.

### Structs across the board interface

A `board` or `event` function takes `const Reading *r`, `Reading *out`,
`const Reading rows[]`, and `Reading out[]`. Declare the struct in the board
file. A pointer to a number isn't allowed there.

`mui_board_api` writes `board_Reading_t` for each struct, with a line that stops
your build if your compiler's sizes or offsets differ from the VM's. A `board`
function gets `NULL` if the script passes `NULL`.

The layout is part of the function's signature. If it changes, `mui_sc_init()`
returns `MUI_SC_E_BOARD` until you rebuild the firmware. The image doesn't list
events, so an outdated `board_raise_<name>()` returns `false` when you call it.

The data of an event is copied into the VM's memory for the call. It must fit
beside the variables, and changes that the script makes to it are lost. Events
also take arrays of numbers. Without the generated header, call `mui_sc_event()`.
In the C export, call `muis_event()`.

## The language

### Example

```c
struct Reading {
    int   minute;
    float celsius;
};

persist int limit = 30;                  // survives power-off
static int count = 0;                    // lasts while the program runs
static Reading history[16];

void add_reading(Reading *r) {
    history[count % len(history)] = *r;
    count += 1;
}

float average(const float values[]) {    // the length travels with the array
    float sum = 0.0;
    for (int i = 0; i < len(values); i++) sum += values[i];
    return len(values) ? sum / len(values) : 0.0;
}

void on_save(button *self) {             // <button onclick="on_save">
    char text[24];
    format(text, "%d readings", count);
    status->text = text;                 // `status` is the element with id="status"
    status->hidden = false;
}
```

### Syntax

The syntax is C: statements end with `;`, blocks use braces, and comments are
`//` and `/* */`. It has `if`, `else`, `while`, `for`, `do`, `switch`,
`break`, `continue`, `return`, the C operators, and `?:`.

### Types

| Type | Meaning |
|---|---|
| `int` | 32-bit signed integer. |
| `float` | 32-bit IEEE number. A switch removes it for a part with no room for soft-float code. |
| `bool`, `char` | One byte each. `char` is unsigned. |
| `void` | A function with no result. |
| `struct Name` | A custom struct. The name alone is also a type. |
| `T name[N]` | An array. |
| `T *` | A reference to a variable, a field, or an array element. |
| `label *`, `button *`, `slider *`, and so on | A reference to an element. There is one type for each tag, and `element *` for any of them. |

Types are checked when the tool compiles. There are no implicit conversions
except `char` to `int` and `int` to `float`. To convert a `float` to an `int`,
write `(int)x`.

### Pointers

Pointers support `&`, `*`, `->`, `[]`, `==`, `!=`, and `NULL`. There is no
pointer arithmetic, and no cast from one pointer type to another. Use an array
and an index where C code would move a pointer.

One rule keeps a pointer from outliving its target: a pointer to a local
variable can go down the call chain as an argument, but you can't store it in a
`static` or a `persist` variable, put it in a struct that outlives the
function, or return it. The compiler enforces the rule.

### Strings

A string is a `char` array that ends with a zero byte, as in C. A string
literal is read-only. The library functions know the size of the destination,
so they can't write past it: `strcpy`, `strcat`, and `format` cut the text and
keep the final zero. The others are `strlen`, `strcmp`, and `parse_int`.

`parse_int(s)` returns the number that `s` starts with. It skips spaces and
tabs, reads a sign and digits, and stops at the first other character. It
returns 0 if there are no digits, and the largest or smallest `int` if the
number doesn't fit.

### Arrays of arrays

```c
int grid[2][3] = { { 1, 2, 3 }, { 4 } };
char names[3][8] = { "one", "two" };

int sum(const int g[][3]) {
    int s = 0;
    for (int i = 0; i < len(g); i++)
        for (int k = 0; k < len(g[i]); k++) s += g[i][k];
    return s;
}
```

Both sizes are constants. `len(grid)` returns the rows, and `len(grid[0])` the
values in a row. A row, such as `names[1]`, is an array, so it works with the
string functions. A parameter names the size of a row, and the rows must match.

A row holds at most 65,535 bytes. `board` and `event` functions don't take
arrays of arrays, and a struct field has one size at most.

### Arrays of variable length

Three forms cover the need:

- **Array parameters.** `int sum(const int a[])` accepts any length, and
  `len(a)` returns it.
- **Local arrays sized at run time.** `int a[n];` takes room from the VM stack
  and frees it when the block ends.
- **Board functions.** An array argument reaches C as a pointer and a length.

`static` and `persist` arrays need a constant size. There is no `malloc`.

### Elements

Each `id` in the screen is a constant of the matching type, so the compiler
reports a wrong member, such as `status->value` on a label. Members and methods
are the ones in [Tags and attributes reference](RUNTIME_TAGS.md), with types.
`find("id")` returns an `element *` or `NULL`. To narrow it, write
`(slider *)find("level")`, which is `NULL` if the element isn't a slider.
`bind` stays as a statement, and the compiler finds what the expression reads,
so the device doesn't have to track it at run time.

### What the language leaves out

The preprocessor and headers, `union`, bit fields, `typedef`, `enum` (a
candidate for later), function pointers, `goto`, variadic functions that you
write, `unsigned` and the other integer widths, `double`, pointer arithmetic,
casts between pointer types, `sizeof`, and heap allocation. Where a function
name is an argument, as in `after(500, tick)`, the compiler checks its
signature.

## The board interface

You declare both directions in one file, for example `board.muis`. Studio edits
the same file through a form.

```c
struct Reading { int minute; float celsius; };

// The script calls these. You write them in C.
board int   adc_read(int channel);
board void  store_log(const Reading rows[]);
board void  serial_number(char out[]);

// The firmware raises these. A screen may define a function with the same name.
event void  temperature_changed(float celsius);
event void  frame_received(const char data[]);
```

The tool writes `board_api.h` and `board_api.c`:

```c
typedef struct { int32_t minute; float celsius; } board_reading_t;

int32_t board_adc_read(int32_t channel);                        /* you write */
void    board_store_log(const board_reading_t *rows, size_t rows_len);
void    board_serial_number(char *out, size_t out_size);

bool    board_raise_temperature_changed(float celsius);         /* you call */
bool    board_raise_frame_received(const char *data, size_t data_len);
```

Rules:

- A `const` array is read-only. Without `const`, the function may write it, up
  to the length.
- A pointer that the script passes is valid only during the call. Don't keep
  it.
- Call the `raise` functions from the main context. To signal from an
  interrupt, set a flag and raise the event from your loop. An event that the
  current screen doesn't define returns `false`.
- The header and the bytecode carry a hash of the declarations. The loader
  refuses bytecode that was compiled against a different board file, so a
  mismatch fails at load and not in a call.
- For the simulator and Studio, the tool can write stub functions that log the
  call.

This replaces `mui_rt_native_t`, which passes one string and returns one
number.

## Execution

### Measured today

These are object sizes for Cortex-M0+ (GCC 13, `-Os`) before the linker drops
unused code, so read them as upper bounds. The test firmware with TinyScript is
45,242 B of flash and 5,072 B of RAM, measured after linking.

| Part | Flash | Static RAM |
|---|---|---|
| `rt/ts/tinyscript.c` (the interpreter) | 5.6 KB | 0.6 KB |
| `rt/ts/mui_rt_ts.c` (the binding to elements) | 4.7 KB | 0.7 KB |

The script memory that you give the engine comes on top. The test firmware
gives it 2 KB.

### The three options

**Every number in this table is an estimate.** Nothing is built or measured.

| | (a) Interpret source on the device | (b) Compile on the host, run bytecode | (c) Export to C only |
|---|---|---|---|
| Flash for the engine | 20 to 30 KB: lexer, parser, type checker, evaluator, element binding | 8 to 12 KB: VM, checks, element binding | 0 KB |
| RAM | 4 to 8 KB: source, symbols, types, values | 1 to 3 KB: stack and globals, sizes known when you compile | Only your variables |
| Flash for each screen | The source text | Bytecode, likely 30 to 60% of the source | Machine code |
| Change a screen without new firmware | Yes | Yes, if the board file is unchanged | No |
| Speed | Slow | About 30 to 100 times slower than C | C speed |
| Type errors appear | On the device | When you build | When you build |

### Recommendation

Use **(b)**, and write the compiler front end so that it also serves **(c)**.

- A typed language with structs and pointers is much more work to parse and
  check than TinyScript. On a part of this class, that code doesn't belong on
  the device.
- The estimated VM is about the size of TinyScript and its binding, so the
  firmware should not grow much.
- A firmware that never changes screens in the field uses the export and pays
  nothing for a VM.

**About not shipping a compiler.** The compiler runs on your PC, inside Studio
and as a command-line tool, and the device never compiles anything. This fits
the earlier concern only if the concern was the device. If you meant that
nobody who makes screens should need a compile step, then (b) and (c) don't
fit, and (a) is the only option, at about twice the flash. See the open
questions.

## Safety

The VM checks every access. A failed check is a *trap*: the VM stops the
current handler, logs the file and line, and returns to the main loop. The
screen keeps running, and later events still work. Variables that the handler
already changed stay changed.

| Fault | Result |
|---|---|
| `NULL` or a removed element | Trap. An element reference is an index and a generation number, not an address, so a new element can't be mistaken for an old one. |
| Array index out of range | Trap. Every pointer carries its bounds. |
| Local array too large, or negative | Trap before anything is written. |
| Recursion too deep | Trap when the stack is full. |
| Loop that never ends | Trap after a step limit for each handler, which you set. |
| Division by zero | Trap. |
| Integer overflow | Wraps. A `float` too large for an `int` stops at the limit. |
| String longer than its destination | Cut, with the final zero kept. |
| Damaged bytecode | The loader checks a CRC, and the VM checks every jump and slot. |

The bytecode checks protect against damage and compiler errors. They aren't a
security boundary against bytecode that someone wrote to attack the device.

In the C export, the tool writes the same index and `NULL` checks, with a
switch that turns them off. A board function is your C code, and nothing checks
it.

## static and persistence

In C, `static` lasts while the program runs. `store` in TinyScript survives
power-off through your firmware hooks. You asked for `static` to replace
`store`, so choose one:

| Option | Meaning | For | Against |
|---|---|---|---|
| A. `static` is persistent | Every `static` is saved. | Matches your words. One keyword. | Differs from C. Every counter wears the flash. |
| B. `static` and `persist` | `static` as in C. `persist` is also saved. | No surprise for a C programmer. Writes are visible in the code. | One more keyword. |
| C. A list in the board file | The board file names the saved variables. | The firmware owner controls flash use. | The meaning is far from the variable. |

The recommendation is **B**.

In every option:

- A variable in a screen keeps its value when you leave the screen and come
  back. The compiler knows the size of all of them, so their RAM is fixed.
- Your hooks store bytes under a key:
  `load(key, buffer, size)` and `save(key, buffer, size)`. Structs and arrays
  work. Pointers and element references can't be saved.
- The VM saves a changed value after the handler returns, not at each
  assignment. You decide how to limit flash wear.
- If the type of a saved variable changes, the VM uses the initial value.

## Screens

### The problem today

This is confirmed in `rt/src/mui_rt_nav.c`. `mui_rt_set_pages()` takes a
function that returns a `const char *` and a length, and `mui_rt_navigate()`
passes that text to `mui_rt_load()`. Navigation never calls
`mui_rt_load_asset()` or `mui_rt_load_packed()`. So:

- Pages in internal flash or in memory-mapped external flash work.
- Pages in external flash that isn't memory-mapped work only if your function
  copies the whole page into a RAM buffer first.
- Compressed pages don't work with navigation at all.

You don't need a filesystem. You do need the text at an address.

### The bundle

A host tool packs the project into one image that you write to any flash:

| Part | Contents |
|---|---|
| Header | Magic, version, board hash, screen count, size, CRC |
| Screen table | For each screen: name, offset, size, and kind (XML, packed XML, or compiled) |
| Screen data | One entry for each screen |

```c
static const mui_asset_t screens = MUI_ASSET_EXT(0x100000);
mui_rt_set_bundle(&screens);    /* proposed */
mui_rt_navigate("home");
```

The runtime searches the table with a small buffer on the stack and keeps no
copy of it in RAM. It loads an entry with the loaders that exist today, so a
screen streams in pieces. `goto`, `back`, and `navigate` don't change.
`mui_rt_set_pages()` stays for screens that you generate yourself. The estimated
cost is 0.4 to 0.7 KB of flash. Fonts and images can join the bundle later.

### Keep XML or replace it

| | Keep XML | Compile the layout to binary | Build the layout in the script |
|---|---|---|---|
| You and Studio edit | XML | XML | Code |
| On the device | XML parser (about 2.2 KB) | A small record reader, so likely 2 to 4 KB less flash (estimate) | Only the VM |
| Screen size | Largest, and compresses well | Smallest | Small |
| Studio | Works today | New exporter | Loses its round trip between canvas and file |
| Text that arrives at run time | Works | Needs the XML loader too | No |

Keep XML as the source. Add the binary form later as a kind of bundle entry,
with the XML loader behind a switch. Don't move layout into code.

## What breaks

| Area | Effect |
|---|---|
| Documents | Every `<script type="tinyscript">` needs a rewrite. Automatic conversion isn't reliable, because TinyScript has no types. The layout XML doesn't change. |
| `store` | Replaced by `persist`. Saved values don't carry over unless you write a migration. |
| Templates | `list->add(row, ...)` needs typed arguments in place of `$1` to `$9`. The design of templates is still open. |
| Handlers | `onclick="f"` stays. The signature of `f` becomes `void f(button *self)`, or no parameter. |
| Natives | `mui_rt_native_t` goes. Board declarations replace it. |
| Studio | The script editor, completion, checks, parser, and C generator for TinyScript (`Script*`, `Ts*` in `studio/src/core`) need replacements. It needs a form for the board file. |
| Export subset | [The subset for a static export](RUNTIME_EXPORT.md) gets much simpler, because one compiler defines both. |
| Packed documents | The format doesn't change. A compiled entry compresses less than XML. |
| Tests and budgets | The `rt_ts_*` tests and the TinyScript size checks need new versions, with new budgets. |

## Stages

Each stage is useful by itself, and TinyScript keeps working until stage 5.

1. **The bundle.** Screen table, `mui_rt_set_bundle()`, and a pack tool. XML and
   TinyScript stay as they are.
2. **The board file.** The declaration format and the C generator.
3. **The compiler and the C export.** The language runs through your C
   compiler and in the simulator. This tests the design before a VM exists.
4. **The VM.** Behind its own switch, next to TinyScript. Measure flash and RAM
   before you go on.
5. **Remove TinyScript**, after the examples and Studio use the new language.
6. **Optional:** the binary layout.

## Open questions

1. **Compile step.** Is a compile step on the PC acceptable for everyone who
   makes screens? The recommendation depends on it.
2. **`static`.** Option A (every `static` is saved) or option B (`persist`)?
3. **Old documents.** Can TinyScript be removed, or must both engines stay for
   a release?
4. **Field updates.** Must you change screens without new firmware? If not,
   the C export alone is enough, and the VM isn't needed.
5. **Target part.** What flash and RAM does the smallest supported part have?
   It decides `float` and the VM budget.
6. **Pointers.** Is the limit of no pointer arithmetic and no stored pointers
   to locals acceptable?
7. **`float`.** Is it needed in the first version?
