# Script reference

This appendix is a lookup for the two script languages of
[The script language](08-script-language.md). For TinyScript, it gives a compact summary and links
to the pages that hold the full tables. For the typed language, no such page exists, so this
appendix is the reference. It is written from
the compiler (`rt/sc/mui_sc_compile.c`), the VM (`rt/sc/mui_sc_vm.c`), the headers `rt/sc/mui_sc.h`
and `rt/sc/mui_sc_bc.h`, and the tests `tests/test_sc.c`, `tests/test_rt_sc.c`, and
`tests/test_board_api.c`.

## TinyScript

The authoritative pages for TinyScript are the following:

- [Script language reference](../RUNTIME_LANGUAGE.md): the language, the methods, the functions,
  and the measured switches.
- [Tags and attributes reference](../RUNTIME_TAGS.md#the-attributes-of-each-tag): the members and
  the events of each tag, in the rows of kind "member" and "sends".
- [Script examples](../RUNTIME_EXAMPLES.md): one tested document for each feature.
- `rt/include/mui/mui_rt_lang.h`: the same language as C data, for tools.
  [The table of the script language](../RUNTIME_LANGUAGE.md#the-table-of-the-script-language)
  describes it.

### Statements

The following table lists the statements of TinyScript. A statement ends at a newline or a `;`,
and a comment starts with `#`.

| Statement | Form |
|---|---|
| `var` | `var n = 0` |
| `array` | `array a[4] = 10, 20, 30`. `a[-1]` is the length. |
| `func` | `func name(a, b) { ... }`. At most 4 parameters. An array parameter is written `array v`. |
| `return` | `return value`. A function without it returns 0. |
| `if`, `elseif`, `else` | `if n > 9 { ... } elseif n > 5 { ... } else { ... }` |
| `while` | `while n < 10 { ... }`. Stops with the error "stopped" after `TS_LOOP_LIMIT` laps. |
| `print` | `print "Clicked ", count`. Writes to the text buffer after `begin()`, or to the log. |
| `bind` | `bind bar.value = level.value`. Needs `TS_BIND`. |
| `on` | `on toggle.change { ... }`. Needs `TS_ON`. |

### Values and operators

A variable holds an integer. A string literal, in double quotes or in braces, is a value that you
pass to a function or write to a member. Equal string literals are the same value, so `=` compares
them. An element is a value too: a name that no variable has is looked up as an `id`.

The following table lists the operators, from the ones that bind tightest:

| Level | Operators |
|---|---|
| 1 | `*`, `/`, `%` |
| 2 | `+`, `-` |
| 3 | `&`, `\|`, `^`, `<<`, `>>` |
| 4 | `=`, `<>`, `<`, `>`, `<=`, `>=` |

Equal is `=`, and not equal is `<>`. There are no `&&` and `||`. To combine two comparisons, put
each in parentheses and use `&` or `|`, because those operators bind tighter than a comparison.
Dividing by zero gives 0.

### Functions

The following table groups the built-in functions. The
[table of script functions](../RUNTIME_LANGUAGE.md#the-script-functions) describes each one.

| Group | Functions |
|---|---|
| Elements | `get(element, "member")`, `set(element, "member", value)`, `find("id")` |
| Add and remove | `append("parentId", text)`, `remove(element)` |
| Text | `begin()`, `text()`, with the `print` statement between them |
| Timers | `after(ms, "function")`, `every(ms, "function")`, `cancel(timer)` |
| Pages | `navigate("page")`, `back()` |
| Animation | `animate(element, "member", to, ms)` |
| Firmware | `call("native", argument)`, `log(value)` |
| Constants | `CLICK`, `CHANGE`, `SUBMIT` |

### Element members and methods

The members are `x`, `y`, `w`, `h`, `hidden`, `enabled`, and `opacity` on every element, and
`text`, `checked`, `value`, `selected`, and `choice` on the tags that have them. The
[tags and attributes reference](../RUNTIME_TAGS.md#the-attributes-of-each-tag) says which tag has
which member, and which members a script can only read.

The methods are `show()`, `hide()`, `enable()`, `disable()`, `remove()`, `clear()`,
`add(template, a, b, c)`, and `animate("member", to, ms, ease)`. They need `TS_METHODS`. The
[table of methods](../RUNTIME_LANGUAGE.md#methods-templates-bindings-handlers-and-the-store)
describes each one. The object `store` has members that are your keys, and the method
`store.get("key", fallback)`. It needs `MUI_RT_TS_STORE` and a store from `mui_rt_ts_set_store()`.

### Events

A handler is `func name(who, event)`. The following table lists the events:

| Event | Attribute | `on` name | Value of `event` |
|---|---|---|---|
| The user pressed a button, or a button of a dialog | `onclick` | `click` | `CLICK` (0) |
| A value changed, or the user picked a tab | `onchange` | `change` | `CHANGE` (1) |
| The user pressed Enter in a text field | `onsubmit` | `submit` | `SUBMIT` (2) |
| The user answered a dialog | `onchoice` | None | Arrives as a click. `who.choice` is the button. |

### Limits and switches

The following table lists the limits of TinyScript and its binding, with their defaults:

| Switch | Default | Meaning |
|---|---|---|
| `TS_LOOP_LIMIT` | 5000 | Laps of one `while` before the script stops. 0 means no limit. |
| `TS_STRING_POOL` | 512 | Bytes for string literals. |
| `MUI_RT_TS_TEXT` | 96 | The longest text that `begin()` collects. |
| `MUI_RT_TS_BINDS` | 8 | Bindings that are live at one time. |
| `MUI_RT_TS_BIND_DEPS` | 3 | Elements that one binding reads. |
| `MUI_RT_TS_BIND_PASSES` | 8 | Rounds of bindings in one `mui_rt_tick()`. |
| `TS_METHODS`, `TS_BIND`, `TS_ON`, `MUI_RT_TS_STORE` | 1 | Set one to 0 to leave the feature out. |

## The typed language

The typed language has no reference page of its own.
[A typed script language and a screen bundle](../SCRIPT_LANGUAGE_DESIGN.md) is its design page, and
parts of that page are a proposal. This section lists what the compiler accepts today.

### Source units

The following table lists the kinds of source that the compiler takes.

| Unit | Holds | Sees |
|---|---|---|
| The board file | Only `board` and `event` declarations, and the structs that they use | Nothing else |
| The root script, screen 0 | Variables, functions, structs | Itself and the board file. No elements. |
| A script of a screen, 1 to 255 | Variables, functions, structs, `bind` | Itself, the other scripts of its screen, the root script, the board file, and the elements of its screen |

At its top level, a script holds declarations only. A function can be called before the line that
defines it. A screen's variable that has the name of a root variable hides it, and the compiler
gives a warning.

### Lexical rules

- Comments are `//` to the end of the line, and `/* */`.
- A name starts with a letter or `_`, and goes on with letters, digits, and `_`.
- An integer literal is decimal or `0x` hexadecimal. A literal with a point or an exponent, such as
  `1.5` or `3e9`, is a `float`.
- A character literal is `'a'`. A string literal is `"text"`. The escapes in both are `\n`, `\t`,
  `\r`, `\0`, `\\`, `\"`, and `\'`.
- The reserved words are `void`, `int`, `float`, `bool`, `char`, `if`, `else`, `while`, `for`,
  `do`, `break`, `continue`, `return`, `static`, `persist`, `const`, `board`, `event`, `struct`,
  `switch`, `case`, `default`, `true`, `false`, `NULL`, `bind`, and the built-in function names of
  [Built-in functions](#built-in-functions).

### Types

The following table lists the types.

| Type | Meaning |
|---|---|
| `int` | 32-bit signed integer. Arithmetic wraps. |
| `float` | 32-bit number. `MUI_SC_FLOAT=0` removes it from the VM. |
| `bool` | One byte, `true` or `false`. |
| `char` | One byte, unsigned. |
| `void` | A function with no result, or an empty parameter list. |
| `struct Name { ... };` | A struct. Afterward, `Name` alone is the type. |
| `T name[N]` | An array of `N` elements, 1 to 1,000,000. |
| `T name[R][C]` | An array of arrays, with two constant sizes. A row holds at most 65,535 bytes. |
| `T *` | A pointer to a number, a `bool`, a `char`, or a struct. |
| `element *`, `label *`, `button *`, and so on | An element. `element *` is any element. |

The element types are `element`, `label`, `button`, `checkbox`, `toggle`, `slider`, `progress`,
`textfield`, `panel`, `image`, `row`, `column`, `grid`, `separator`, `tabview`, `tab`, `dialog`,
and `keyboard`.

The following rules apply to types:

- **Conversions.** A `char` or a `bool` becomes an `int`, and any of the three becomes a `float`,
  without a cast. A literal from 0 to 255 fits a `char`. Every other conversion needs a cast:
  `(int)`, `(float)`, `(char)`, or `(bool)`. A `float` that is too large for an `int` stops at the
  limit.
- **Structs.** A struct holds numbers, `bool`, `char`, one-dimensional arrays of them, and structs
  that are declared before it. It holds no pointers. Declare a struct outside every function. `=`
  copies a whole struct, and a struct starts as zeros. A function doesn't take or return a struct by
  value: pass a pointer. A project has at most 64 structs, with at most 32 fields each.
- **Pointers.** `&` takes the address of a variable, a field, or an array element, and `*` and `->`
  follow a pointer. A pointer lives only in a local variable or a parameter, and a function doesn't
  return one. There is no pointer arithmetic, no `[]` on a pointer, and no pointer to a pointer. A
  pointer compares only with a pointer of its type or with `NULL`, by `==` or `!=`. Using a `NULL`
  pointer traps.
- **Arrays.** `len(a)` gives the number of elements. An array parameter, `const int a[]`, accepts
  any length. A local array can take its size from an expression, as in `int a[n];`. A `static`,
  `persist`, or top-level array needs a constant size. An initializer is `{ 1, 2, 3 }`, and the
  elements that it doesn't name are zero. `char s[] = "text";` takes its size from the text.
- **Elements.** An element lives only in a local variable or a parameter, as in
  `label *s = status;`. It compares only with `NULL`.

### Declarations

The following table lists the words that go before a declaration.

| Word | Effect |
|---|---|
| None, in the root script | The variable lives as long as the VM. |
| None, at the top of a screen's script | The variable starts again each time the screen loads. |
| None, in a function | A local variable. |
| `static` | The variable lives as long as the VM. In the root script it has no effect, and the compiler gives a warning. |
| `persist` | As `static`, and the VM loads the value at the start and saves it after a call that changed it. |
| `const` | The variable, array, or pointer target is read-only. |
| `board` | Declares a function that the firmware provides: `board int adc_read(int channel);` |
| `event` | Declares a function that the firmware raises: `event void tick(void);` |

A function returns `void`, `int`, `float`, `bool`, or `char`. A parameter is a value, an array, a
pointer, or an element. A function has at most 16 argument cells, where an array takes two.

A `board` or `event` function takes values, one-dimensional arrays, and pointers to structs. It
doesn't take elements, arrays of arrays, or pointers to numbers. A script function that has the
name of an `event` must take what the event declares, or the compiler reports an error.

### Statements

The following table lists the statements.

| Statement | Notes |
|---|---|
| `{ ... }` | A block. Local arrays sized at run time are freed when it ends. |
| `if (c) ... else ...` | The condition is a `bool` or an integer. Compare a `float` or a pointer first. |
| `while (c) ...`, `do ... while (c);`, `for (init; c; step) ...` | `for` can declare its variable: `for (int i = 0; ...)`. |
| `switch (v) { case 1: ... default: ... }` | `v` is an `int`, a `char`, or a `bool`. A `case` is a number or a character, with an optional `-`. A case without `break` falls through. Put braces around a case that declares a variable. |
| `break;`, `continue;` | `break` leaves a loop or a `switch`. `continue` belongs in a loop. |
| `return;`, `return value;` | |
| `bind element->member = expression;` | Outside every function, in a script of a screen. |
| An expression and `;` | A call, an assignment, `++`, or `--`. |

### Operators

The following table lists the operators, from the ones that bind tightest. The order is that of C.

| Level | Operators | Operands |
|---|---|---|
| Postfix | `a[i]`, `s.field`, `p->field`, `e->member`, `e.member`, `f(...)`, `x++`, `x--` | |
| Prefix | `-`, `!`, `~`, `++x`, `--x`, `&x`, `*p`, `(type)x`, `(slider *)e` | `~` takes integers. |
| 10 | `*`, `/`, `%` | `%` takes integers. |
| 9 | `+`, `-` | |
| 8 | `<<`, `>>` | Integers |
| 7 | `<`, `<=`, `>`, `>=` | The result is a `bool`. |
| 6 | `==`, `!=` | Also pointers and elements, against `NULL`. |
| 5, 4, 3 | `&`, then `^`, then `\|` | Integers |
| 2, 1 | `&&`, then `\|\|` | The right side runs only if it is needed. |
| | `c ? a : b` | Both sides have the same type, or are both strings. |
| | `=`, `+=`, `-=`, `*=`, `/=`, `%=`, `&=`, `\|=`, `^=`, `<<=`, `>>=` | A text member and a struct take only `=`. |

When one side of an arithmetic operator or a comparison is a `float`, the other side becomes one.
Integer division by zero, and a remainder by zero, trap. Integer overflow wraps: the test
`tests/test_sc.c` checks that `2147483647 + 1` is `-2147483648`.

### Built-in functions

The following table lists the built-in functions. Their names are reserved.

| Function | Result | Does |
|---|---|---|
| `print(value)` | `void` | Sends one number, `bool`, `char`, or string to the log. |
| `len(array)` | `int` | The elements of an array, or the rows of an array of arrays. |
| `strlen(s)` | `int` | The bytes before the final zero. |
| `strcmp(a, b)` | `int` | -1, 0, or 1. |
| `strcpy(dst, src)`, `strcat(dst, src)` | `void` | Copy or append. They cut the text to fit `dst` and keep the final zero. |
| `parse_int(s)` | `int` | The number that `s` starts with: it skips spaces and tabs, and reads a sign and digits. 0 if there are no digits, and the largest or smallest `int` if the number doesn't fit. |
| `format(dst, "format", values...)` | `void` | Writes into the `char` array `dst`, and cuts the text to fit. Use it in a function. |
| `after(ms, f)`, `every(ms, f)` | `int` | Starts a timer that calls `void f(void)`. Returns the timer, or 0 if no timer is free. The name of `f` holds at most 23 bytes. |
| `cancel(timer)` | `bool` | `true` if the timer was running. |
| `navigate("name")` | `bool` | Asks for another screen. `false` if the request is refused. |
| `back()` | `bool` | Asks for the previous screen. `false` if there is none. |
| `find("id")` | `element *` | The element of the screen that shows now, or `NULL`. The `id` holds at most 31 bytes. |
| `asset("name")` | `int` | The handle of a data asset, or 0 if there is none. The name is a string literal. |
| `asset_size(h)` | `int` | The size in bytes, or -1 for a bad handle. |
| `asset_read(h, offset, to)` | `int` | Fills a variable, a struct, or an array from the asset. Returns the number of whole values or structs that it read. |
| `asset_text(h, offset, text)` | `int` | Fills a `char` array and ends it with a zero. Returns the number of bytes. |
| `asset_u8`, `asset_i8`, `asset_u16`, `asset_i16`, `asset_i32` `(h, offset)` | `int` | The number at an offset, or 0 if it isn't all inside the asset. |

An asset call never stops a script. Past the end, at a negative offset, or with a bad handle,
`asset_read()` returns 0 and leaves the rest of its target as it was. Numbers are little-endian. A
struct takes the bytes as they are: each field starts on a multiple of its size, which is 1 byte
for `char` and `bool`, and 4 bytes for `int` and `float`. A read waits for the data, also from
external storage, so read large files in parts. To leave the calls out of the engine, define
`MUI_SC_ASSETS=0`. TinyScript has no asset calls. For the C side, see
[Data assets](../RUNTIME.md#data-assets).

The format of `format` and of the `add` method is a string literal, which the compiler checks
against the values. The following table lists what it holds:

| In the format | Value |
|---|---|
| `%d` | An `int`. |
| `%0Nd` | An `int`, with zeros in front up to the width `N`, at most 20. |
| `%f` | A `float`, with up to 3 decimals. |
| `%.Nf` | A `float`, with `N` decimals, 0 to 6. |
| `%s` | A string. |
| `%c` | A `char`. |
| `%%` | A percent sign. |

### Element members and methods

The following table lists the members. A member that the tag doesn't have is a compile error. An
`element *`, and an element whose tag the compiler doesn't know, accepts every member, and a
missing one traps when the script runs.

| Member | Type | Tags |
|---|---|---|
| `x`, `y`, `w`, `h`, `opacity` | `int` | All |
| `hidden`, `enabled` | `bool` | All |
| `checked` | `bool` | `checkbox`, `toggle` |
| `value` | `int` | `slider`, `progress` |
| `selected` | `int` | `tabview` |
| `text` | String, at most 63 bytes | `label`, `button`, `textfield` |

The following table lists the methods. Each returns a `bool`.

| Method | Does |
|---|---|
| `e->remove()` | Removes `e` and everything inside it. |
| `e->clear()` | Removes everything inside `e`. |
| `e->append(text)` | Reads the string as screen markup and adds its elements inside `e`. `false` if the markup is wrong. |
| `e->add("format", values...)` | Formats a text of at most 255 bytes, and appends it as screen markup. |
| `e->animate("member", to, ms)` | Changes `x`, `y`, `w`, `h`, or `opacity` over `ms` milliseconds, 0 to 65,535. It needs `MUI_CFG_ANIM` in the core. |

There are no `show()`, `hide()`, `enable()`, and `disable()` methods: write `e->hidden = true;` or
`e->enabled = false;`. A cast such as `(slider *)e` gives `NULL` if `e` lacks the member that sets
that type apart: `value`, `checked`, `selected`, or `text`. So the cast doesn't tell a slider from a
progress bar.

### Events and handlers

The following table lists the ways that a script function runs.

| Source | The function |
|---|---|
| `onclick`, `onchange`, `onsubmit`, or `onchoice` in the document | `void f(void)`, or `void f(button *self)` with the type of the element. The element needs an `id`. |
| A timer | `void f(void)` |
| An `event` of the board file, raised with `board_raise_<name>()` | The parameters of the declaration |
| `mui_sc_call()` from C | Scalar parameters only |

When the root script and the current screen both have a function of the raised name, both run, the
root's first. The language has no event constants and no `on` statement.

### Traps and limits

A fault in a running script is a trap. The following table lists the status values that
`mui_sc_status_text()` names, which appear in the log with the source line:

| Status | Log text | Cause |
|---|---|---|
| `MUI_SC_E_INDEX` | index out of range | An index outside its array, or a `NULL` pointer |
| `MUI_SC_E_STACK` | stack overflow | Calls deeper than `MUI_SC_DEPTH`, a full memory block, or a local array that is too large or negative |
| `MUI_SC_E_DIVIDE` | division by zero | |
| `MUI_SC_E_STEPS` | step limit | More than `step_limit` instructions in one call |
| `MUI_SC_E_ELEMENT` | no such element or member | The element is gone, or lacks the member |
| `MUI_SC_E_NAME` | no such function | A handler name that no script has, or other parameters |
| `MUI_SC_E_BOARD` | missing board function | The firmware's table doesn't match the image. `mui_rt_sc_start()` returns it. |
| `MUI_SC_E_IMAGE`, `MUI_SC_E_CODE` | bad image, bad code | The image is damaged or from another version |
| `MUI_SC_E_MEMORY` | out of memory | The memory block is too small for the variables |
| `MUI_SC_E_BUSY` | busy | A `board` function called back into the VM |

The following table lists the limits.

| Limit | Value |
|---|---|
| Depth of script calls | `MUI_SC_DEPTH`, 16 |
| Values that expressions and arguments hold at once | `MUI_SC_STACK`, 48 |
| Instructions in one call | `step_limit` of `mui_rt_sc_config_t`. 0 means 1,000,000. |
| Rounds of bindings in one tick | 4 |
| Nesting of expressions and statements in the source | 100 |
| Local variables of one function | 65,532 bytes |
| Screens | 255 |
| Errors and warnings that one compile reports | 50 |

## The same task in both languages

The following table shows how the languages spell the same things.

| Task | TinyScript | The typed language |
|---|---|---|
| Declare a counter | `var n = 0` | `int n = 0;` |
| Write a text | `title.text = "Hi"` | `title->text = "Hi";` |
| Show a number | `count.text = n` | `format(t, "%d", n); count->text = t;` |
| Hide an element | `box.hide()` | `box->hidden = true;` |
| Handler | `func on_ok(who, event) { }` | `void on_ok(button *self) { }` |
| Attach from the script | `on ok.click { }` | Not available |
| Binding | `bind bar.value = vol.value` | `bind bar->value = vol->value;` |
| Timer | `every(1000, "tick")` | `every(1000, tick);` |
| Add a row | `list.add(row, n)` with `$1` in the template | `list->add("<label id='r%d'/>", n);` |
| Change the page | `navigate("settings")` | `navigate("settings");` |
| Call the firmware | `call("backlight", 80)` | `backlight(80);` after `board void backlight(int level);` |
| Keep a value | `store.volume = 30` | `persist int volume = 30;` |
| Log | `log(n)` | `print(n);` |
