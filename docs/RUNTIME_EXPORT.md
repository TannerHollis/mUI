# The subset for a static export

A tool can turn a document and its script into C that runs without the runtime. For the language, see [Script language reference](RUNTIME_LANGUAGE.md). For tags and attributes, see [Tags and attributes reference](RUNTIME_TAGS.md).

The export targets the subset in this page. The runtime keeps every item here
stable, and changes it only with a note in this file.

**Tags.** `mui`, `panel`, `label`, `button`, `checkbox`, `toggle`, `slider`,
`progress`, `separator`, `textfield`, `image`, `row`, `column`, `grid`,
`tabview`, `tab`, `keyboard`, and `dialog`.

**Attributes.** Every attribute in the schema table, including these on every
element: `id`, `x`, `y`, `w`, `h`, `hidden`, `disabled`, `opacity`, `font`,
`bg`, `color`, `radius`, `border`, `border-color`, `shadow`, `onclick`,
`onchange`, `onsubmit`, and `onchoice`. Also `goto="page"` and `back`, which
are a click handler that needs no script. The layout attributes `grow`,
`margin`, `self`, `row`, `col`, `row-span`, `col-span`, and `cell` are in the
subset.

**Script.** Variables, arrays with brackets, strings, `if`, `while`, `func`,
`return`, `print`, element members, `find`, `set`, `get`, `animate`,
`navigate`, `back`, `after`, `every`, `cancel`, `call`, `log`, `begin()` and
`text()`, `on`, and `store`. A script can attach a handler with `on`, even inside
a function, an `if`, or a `while`.

The subset also has `bind` (with the rules under "Bindings in an export"
below), `append`, `remove`, and the methods `add`, `remove`, and `clear`.

**Runtime only.** A static export builds each template as a function when it
compiles, and it can't build one while the program runs. These limits remain, and
the export reports each one as an error when it builds:

- **A template that the script builds at run time.** `add` and `append` need the
  markup as a text in the script. `var row = {<label/>}` followed by `list.add(row)`
  doesn't export.
- **`$1` to `$9` slots in `add()`.** The export fills no slot. Put the changing
  part in a variable, and set it after the `add`.
- **A `dialog` in a template.** A template can't add a dialog.
- **`on` for a `dialog`.** The runtime refuses it too. Name a function in the
  `onchoice` attribute.
- **Layout attributes on the top-level elements of a template.** `grow`, `margin`,
  `self`, `row`, `col`, the spans, and `cell` need the parent, which the export
  doesn't know when it builds.
- **A handle that you keep across `remove()`.** The memory of a deleted element
  can belong to a new element later, so keep the id and call `find()` again. The
  runtime has the same rule.

A script that uses one of these still runs on the runtime.

**Bindings in an export.** A static export that supports `bind` must behave as the
runtime does. These rules are what the two share, and the runtime's tests and
the export's tests check the same text:

- **Triggers.** A binding runs again when the user changes an element that it
  reads (a change event), when a write to an element that it reads goes through
  the export's script support (the same writes as `el.member = v`, `set()`,
  `show()`, `hide()`, `enable()`, and `disable()`), when `mui_rt_changed(obj)`
  is called for it, and, if it reads a variable or the `store`, after any script
  code ends. "Script code" is each of these: the statements of a script outside
  any function (the screen's init), an `onclick`, `onchange`, or `onsubmit`
  handler, an `on` body, a timer function (`after` and `every`), and a function
  that C code runs. The marking happens when that code ends, and the bindings
  run in the next tick. Treat them all as functions. An animation that a script started ends the wait for the bindings that
  read the element. A binding doesn't follow an animation frame by frame.
- **Dependencies are elements.** A change to any member of an element marks every
  binding that reads any member of it. The export may know the elements when it
  builds, so it doesn't record them at run time. The marking is by element, not
  by member, in both places.
- **The `store`.** A read of `store.key` or `store.get()` counts as a read of a
  variable. A write by a script is covered by the rule above. Code that writes the
  storage itself calls `mui_rt_changed(NULL)`, which marks every binding.
- **Removed elements.** A binding holds the element, not its `id`. When a script
  removes an element that a binding uses (as its target or as a source), the
  binding is dropped at once, and the log says "bind: dropped". An element that
  `add` or `append` creates later with the same `id` is a new element, and the
  binding doesn't attach to it. After C code removes an element, call
  `mui_rt_changed(NULL)`.
- **One name.** Firmware code that sets a value quietly calls `mui_rt_changed(obj)`
  in the runtime and in an export, with the same meaning. The export defines a
  function with that name and signature in its support layer, so the firmware
  code doesn't change. `mui_rt_changed(NULL)` means that anything may have changed.
- **Evaluation.** The marked bindings run in slot order, which is the order of
  the `bind` statements. A binding writes a number only if it changed since the
  last write, and a string only if it differs from the member's current text.
  Each binding keeps the last number that it wrote, so a number isn't written
  again while the expression gives the same value, even if something else changed
  the member in the meantime. A write
  marks the bindings that read the written element, and they run in the next
  round. Rounds repeat until nothing is marked, up to 8 (`MUI_RT_TS_BIND_PASSES`)
  per tick. Then the bindings that are still marked are dropped, and the log
  says "bind: loop dropped".
- **Limits.** At most 8 bindings (`MUI_RT_TS_BINDS`) are live, and an expression
  reads at most 3 different elements (`MUI_RT_TS_BIND_DEPS`), or the export stops
  with an error and the runtime logs "bind: too many sources". Binding the same
  member again replaces the old binding. A binding whose element is gone is
  dropped, and the log says "bind: dropped".
- **When.** The work happens in `mui_rt_tick()` in the runtime, and in the export's
  `ui_tick()`. Nothing runs between those calls. In one pass of the main loop the
  order is: animation steps (`mui_tick()`), then the timers, then a pending page
  change, then the bindings, and then the drawing (`mui_refresh()`). A binding
  that waits for an animation sees it end in the tick after the animation's last
  step.

**Limits of the subset.** These are differences between the runtime and the
export, and the export reports them:

- **Variable scope.** The runtime lets a function see the variables of the
  function that calls it. C can't, so the export stops with an error when a
  function uses a variable of its caller. Pass the value as an argument.
- **Array length.** The runtime accepts any expression as the length of an
  array, as in `array a[n + 1]`. The export needs a number that it can read
  when it builds, such as `array a[8]`.
- **Closed dialogs.** The runtime can open a closed dialog later, by appending
  it. The export has no append, so it skips a `dialog` that isn't `open="true"`
  and warns.
- **A dialog after an answer.** A dialog deletes itself when the user answers.
  After that, the runtime and the export agree: `mui_rt_find()` returns NULL
  for its id, a script's `find()` gives 0, and `get()` on a handle that the
  script kept gives 0 and writes "get: no such element or property" to the
  log. This holds for any element that was deleted.

**Classes and style rules.** The `class` attribute and `<style>` rules are in
the subset, but the export applies them when it builds, not when the program
runs. It folds each rule into the attributes of the elements, in the order that
the runtime uses: an attribute on the element beats a class rule, a class rule
beats a tag rule, and a later rule beats an earlier one. As in the runtime, an
element takes the last 8 rules that match it, and a rule has at most 8
declarations (`MUI_RT_RULE_DECLS`). The exported code has no rules and no
classes.
