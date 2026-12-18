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

**Script.** The whole `muis` language. One compiler makes both the bytecode for
the runtime and the C of the export, so the two behave the same, with these
differences:

- **No step limit.** A loop that never ends stops the export, where the runtime
  stops the function after `step_limit` steps.
- **Your code calls the screen.** Call `muis_enter()` each time a screen loads,
  then `muis_bind()`. Call `muis_bind()` again after a handler, a timer, or an
  event runs, and after your code changes an element that a binding reads.
- **You provide the elements.** Timers, navigation, `find()`, and the element
  methods go to one function that you write, `muis_system()`. The header lists
  what it receives.
- **Templates.** The export builds `muis_add_<Name>()` for each template, which
  you write. It makes a copy and returns its number, or 0.

The header `muis_scripts.h` documents each function.

**Classes and style rules.** The `class` attribute and `<style>` rules are in
the subset, but the export applies them when it builds, not when the program
runs. It folds each rule into the attributes of the elements, in the order that
the runtime uses: an attribute on the element beats a class rule, a class rule
beats a tag rule, and a later rule beats an earlier one. As in the runtime, an
element takes the last 8 rules that match it, and a rule has at most 8
declarations (`MUI_RT_RULE_DECLS`). The exported code has no rules and no
classes.
