# The subset for a static export

A tool can turn a document and its script into C that runs without the runtime. For the language, see [Script language reference](RUNTIME_LANGUAGE.md). For tags and attributes, see [Tags and attributes reference](RUNTIME_TAGS.md).

A tool can turn a document and its script into C that runs without the
runtime. That export targets the subset in this section. The runtime keeps
every item here stable, and changes it only with a note in this file.

**Tags.** `mgui`, `panel`, `label`, `button`, `checkbox`, `toggle`, `slider`,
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
`navigate`, `back`, `after`, `every`, `cancel`, `call`, `log`, and `begin()` and
`text()`.

**Runtime only.** A static export doesn't support these, because they need the
runtime to build or watch elements while the program runs:

- `append` and `remove`, and the methods `add` and `clear`.
- `bind`.
- `on`, which attaches a handler from a script. Use the `onclick` and `onchange`
  attributes instead.
- `store`.

A script that uses one of these still runs on the runtime.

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
  After that, the runtime and the export agree: `mg_rt_find()` returns NULL
  for its id, a script's `find()` gives 0, and `get()` on a handle that the
  script kept gives 0 and writes "get: no such element or property" to the
  log. This holds for any element that was deleted.

**Classes and style rules.** The `class` attribute and `<style>` rules are in
the subset, but the export applies them when it builds, not when the program
runs. It folds each rule into the attributes of the elements, in the order that
the runtime uses: an attribute on the element beats a class rule, a class rule
beats a tag rule, and a later rule beats an earlier one. As in the runtime, an
element takes the last 8 rules that match it, and a rule has at most 8
declarations (`MG_RT_RULE_DECLS`). The exported code has no rules and no
classes.
