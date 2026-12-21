# The design of the script language

`muis` is the language of the scripts in a screen. It is typed and has the syntax of C.
This page explains its rules and the choices behind them. For the functions and methods
that a script can call, see [Script language reference](RUNTIME_LANGUAGE.md).

## How scripts run

A compiler on your computer turns the scripts of a project into bytecode, and a small VM
on the board runs it. The board never reads script text.

| Part | Where | Runs on |
|---|---|---|
| The compiler | `rt/sc` | Your computer |
| The VM and its binding to the runtime | `rt/src/mui_sc_vm.c`, `rt/src/mui_rt_sc.c` | The board |
| The C export, `mui_sc_emit_c()` | `rt/sc/mui_sc_emit.c` | Your computer |

The reasons for this split:

- **Small.** The parser and the type checker of a language with structs and pointers are
  large, so they stay off the board.
- **Early errors.** A wrong type, `id`, or member fails the build, with its line.
- **Change a screen without new firmware.** Bytecode is data in the bundle.
- **No VM if you don't need one.** The C export translates the same bytecode to C, so both
  behave the same, except that the C has no step limit.

The VM allocates nothing. The compiler finds the deepest stack that the scripts can
reach, so the memory that they need is known when you build. See
[Memory](guide/12-memory.md) for how to give it, and
[Size breakdown](RUNTIME_SIZE_BREAKDOWN.md) for what the VM costs.

`mui/mui_sc.h` declares the compiler and the VM. Neither depends on the rest of the
runtime. `mui_sc_symbols()` lists the names of a source for completion in an editor.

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
| `int` | A 32-bit signed integer. |
| `float` | A 32-bit IEEE number. `MUI_USE_FLOAT=0` removes it for a part with no room for floating point in software. |
| `bool`, `char` | One byte each. `char` is unsigned. |
| `void` | A function with no result. |
| `struct Name` | A struct of your own. The name alone is also a type. |
| `T name[N]` | An array. |
| `T *` | A pointer to a variable, a field, or an array element. |
| `label *`, `button *`, `slider *`, and so on | A pointer to an element. There is one type for each tag, and `element *` for any of them. |

The compiler checks the types. The only implicit conversions are `char` to `int` and
`int` to `float`. To convert a `float` to an `int`, write `(int)x`.

### Variables that last

| Declaration | Keeps its value |
|---|---|
| `int x` at the top of a screen's script | Until the screen loads again |
| `static int x` | While the program runs, as in C |
| `persist int x` | When the power is off, too |

`static` and `persist` are separate words so that each write to flash is a choice. For
`persist`, you write two functions, `load` and `save`, that keep bytes under a key. The VM
saves a changed value after the handler returns, not at each assignment. Your
`load` returns false if it has no value of that size under the key, for example because an
update changed the variable's type. The variable then gets its initial value. You can't save
a pointer.

### Structs

A struct holds numbers, `bool`, `char`, one-dimensional arrays of them, and
other structs that are declared before it. `=` copies a whole struct. A struct
starts as zeros: there are no initializer lists, and a function doesn't take or
return one by value. Pass a pointer, or a `const` array.

### Pointers

Pointers support `&`, `*`, `->`, `==`, `!=`, and `NULL`. There is no pointer arithmetic,
no `[]` on a pointer, and no cast from one pointer type to another. Where C code would
move a pointer, use an array and an index.

A pointer lives only in a local variable or a parameter, and a function doesn't return
one. So a pointer can't outlive what it points to. A `NULL` pointer stops the function
that uses it: see [Safety](#safety).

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
reports a wrong member, such as `status->value` on a label.

- A screen's scripts use its ids as names. The root script can't, and gets
  elements as parameters.
- The members are `x`, `y`, `w`, `h`, `hidden`, `enabled`, `opacity`,
  `checked`, `value`, `selected`, and `text`. `.` and `->` are the same.
- A text that a script reads or writes holds at most 63 bytes. Each place that
  reads one takes 64 B of variable memory.
- A handler takes nothing, or the element: `void on_ok(button *self)`.
- You can keep an element in a local variable: `label *s = status;`.

The compiler doesn't read screen markup. You give it a list of ids and tags, which
`mui_sc_elements_from_xml()` in `rt/sc/mui_sc_xml.h` makes from a screen. For the scripts
of a bundle, see [Run the scripts](SCREEN_BUNDLE_DESIGN.md#run-the-scripts).

### Timers, navigation, and elements

| Call | Result |
|---|---|
| `after(ms, f)`, `every(ms, f)` | Runs `void f(void)` once, or again and again. Returns the timer as an `int`, or 0 if no timer is free. The name of `f` holds at most 23 bytes. |
| `cancel(timer)` | `true` if the timer was running. |
| `navigate("name")`, `back()` | Changes the screen after the handler returns. `false` if there is no screen to go to. |
| `find("id")` | The element, or `NULL`. The `id` holds at most 31 bytes. |
| `template("Name")`, `template("Name", e)` | Makes a copy of a template in the current screen, or in `e`. A `Name *`, or `NULL` if it can't. |
| `e->remove()`, `e->clear()` | Removes `e`, or everything inside `e`. |
| `e->animate("x", to, ms)` | Changes a member over time. An easing name is an optional fourth argument. |
| `event_source()` | The element where the current click or change started, or `NULL` if it has no `id`, or if a timer or the firmware called you. |
| `event_stop()` | Keeps the current click from going to the parents. |

You can compare an element only with `NULL`. A cast such as `(slider *)e` gives
`NULL` if `e` doesn't have the member that sets a slider apart, `value`. So the
cast doesn't tell a slider from a progress bar.

The result of `find()` stays valid until the same `find()` in the source runs
again. In the runtime, a page change stops every timer, including the timers
that the root script started. Start a timer again on the page that needs it.

In the C export, these calls go to one function that you write,
`muis_system()`. The header lists what it receives.

### Format text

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

### Add copies of templates

A template is a screen with one element, of any kind. You design it in Studio,
and its name, such as `Popup`, is a type in every script:

```c
void add_pump(button *self) {
  Popup *p = template("Popup");     // in the current screen
  p->x = 20;
  p->title->text = "Stop the pump?";
  Row *r = template("Row", sidebar);
}
```

A script can make any number of copies. The compiler checks the template name and every part name, so a misspelled name
fails the build. A part is the element with that `id` in the template, and each
copy has its own parts. `r->remove()` deletes a copy. A copy stays in the
parent that you create it in.

A template can have a script of its own. It holds functions only, and a part's
`id` there names that part of the copy where the event started. The template's
name means that copy, so this function deletes the row whose button was tapped:

```c
void delete_row(button *self) { Row.remove(); }
```

A pointer to a copy lives in a local variable or a parameter. To reach the parts
through a parameter, type it `Row *`.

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

### What the language leaves out

The preprocessor and headers, `union`, bit fields, `typedef`, `enum`, function pointers,
`goto`, variadic functions that you write, `unsigned` and the other integer widths,
`double`, pointer arithmetic, casts between pointer types, `sizeof`, and heap allocation.
Where a function name is an argument, as in `after(500, tick)`, the compiler checks its
signature.

## The board interface

You declare the functions between scripts and firmware in one file, for example
`board.muis`:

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

`mui_board_api` writes `board_api.h` and `board_api.c` from it. The header has the C type
of each struct, such as `board_Reading_t`, and declares two groups of functions:

- `board_<name>()`, such as `board_adc_read()`, which you write.
- `board_raise_<name>()`, such as `board_raise_temperature_changed()`, which you call to
  raise an event.

An array reaches C as a pointer and a length. A `board` or `event` function also takes
`const Reading *r`, `Reading *out`, `const Reading rows[]`, and `Reading out[]`. A pointer
to a number isn't allowed there.

The rules:

- A `const` array is read-only. Without `const`, the function may write it, up
  to the length.
- A pointer that the script passes is valid only during the call. Don't keep it. It is
  `NULL` if the script passes `NULL`.
- Call the `raise` functions from the main context. To signal from an
  interrupt, set a flag and raise the event from your loop. An event that the
  current screen doesn't define returns `false`.
- The data of an event is copied into the VM's memory for the call. It must fit
  beside the variables, and changes that the script makes to it are lost.
- Don't call `mui_deinit()` or `mui_rt_end()` from a `board` function: the script that
  called it is still running.

The names and the signatures must match. A signature includes the layout of each struct.
If a `board` function is missing or differs, the scripts don't start, and
`mui_rt_begin()` returns false. The image doesn't list events, so an outdated
`board_raise_<name>()` returns `false` when you call it. The header also stops your build
if your compiler lays out a struct differently from the VM.

In the C export, call `muis_event()` to raise an event.

## Safety

The VM checks every access. A failed check is a *trap*: the VM stops the
current handler, logs the line, and returns to the main loop. The
screen keeps running, and later events still work. Variables that the handler
already changed stay changed.

| Fault | Result |
|---|---|
| `NULL` or a removed element | Trap |
| Array index out of range | Trap |
| Local array too large, or negative | Trap, before anything is written |
| Recursion too deep | Trap |
| Loop that never ends | Trap after a number of steps for each handler, which you set in `step_limit` |
| Division by zero | Trap |
| Integer overflow | Wraps. A `float` too large for an `int` stops at the limit. |
| String longer than its destination | Cut, with the final zero kept |
| Damaged bytecode | The engine checks a CRC, and the VM checks every jump and slot. |

The bytecode checks protect against damage and compiler errors. They aren't a
security boundary against bytecode that someone wrote to attack the device.

The C export has the same checks of indexes and `NULL`. A `board` function is your C code,
and nothing checks it.

## Open questions

The following additions aren't decided:

- `enum`.
- Arrays with three or more sizes, and arrays of arrays in a struct.
- Initializer lists for structs.
