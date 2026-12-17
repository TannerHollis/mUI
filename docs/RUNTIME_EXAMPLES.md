# Script examples

This page shows how to use the script of a runtime document, from the simplest
example to the most advanced. Each example has a short description, the full
document with its script, and what you see when it runs.

Every document on this page is a file in
[`examples/runtime/snippets`](../examples/runtime/snippets), and the test
`rt_examples` loads each one into the runtime, sends it input, and checks what
the text under "What you see" says. The test `examples_doc` fails if the text on
this page differs from a file. To update the page after you change a file, run
`cmake -DROOT=. -DWRITE=ON -P tests/check_snippets.cmake`.

For the language, see [Script language reference](RUNTIME_LANGUAGE.md). For
tags and attributes, see [Tags and attributes reference](RUNTIME_TAGS.md).

## Before you start

Each document is a page: the firmware gives the runtime a function that returns
the compiled screen of a page by name, and then it shows the first page. Each
document below is the screen file that you compile.

```c
mui_rt_register(tags, tag_count);             /* the tags that your documents use */
mui_rt_ts_init(memory, sizeof memory);        /* the script engine and its memory */
mui_rt_set_pages(get_page, NULL);             /* returns the compiled screen of a page */
mui_rt_navigate("label-button");              /* the page to show first */

for (;;) {                                    /* the main loop */
    mui_tick(ms);                             /* animations */
    mui_rt_tick(ms);                          /* timers, page changes, and bindings */
    mui_refresh();                            /* drawing */
}
```

Examples that use `call` or `store` need two more things. The first is a native
function that the script can call, with `mui_rt_set_natives()`. The second is a
storage hook, with `mui_rt_ts_set_store()`. See [Runtime guide](RUNTIME.md).

Each example says where it works. **Runtime and export** means that it works in
the runtime and in the C that Studio exports. **Runtime only** means that the
export doesn't support it. The list of what the export supports is in
[The subset for a static export](RUNTIME_EXPORT.md).

## Update a label from a button

A handler is a function with two parameters: the element that sent the event,
and the event. Every element id is a variable, so `status.text = "Started"`
sets the text of the label with `id="status"`.

Works in: runtime and export.

<!-- snippet:label-button -->
```html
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

What you see:

- The label says "Ready".
- When you tap the button, the label says "Started", and the button is disabled.

## Show and hide with a toggle

An `if` runs a block when a condition is true. The methods `show()` and
`hide()` change an element. The attribute `hidden` starts the panel hidden.

Works in: runtime and export.

<!-- snippet:toggle-details -->
```html
<mui>
  <toggle id="sw" x="10" y="10" onchange="on_sw"/>
  <panel id="details" x="10" y="40" w="120" h="40" hidden>
    <label x="4" y="4">The details</label>
  </panel>
  <script type="tinyscript"><![CDATA[
    func on_sw(who, event) {
      if who.checked {
        details.show()
      } else {
        details.hide()
      }
    }
  ]]></script>
</mui>
```

What you see:

- The panel starts hidden.
- When you switch the toggle on, the panel appears. When you switch it off, the
  panel hides again.

## Use arrays, conditions, and loops

An array has a fixed length, and the items that you don't set are 0. A `while`
loop repeats a block, and `if`, `elseif`, and `else` pick one.

Works in: runtime and export.

<!-- snippet:arrays-loops -->
```html
<mui>
  <label id="sum" x="10" y="10">0</label>
  <label id="verdict" x="10" y="30"></label>
  <script type="tinyscript"><![CDATA[
    array scores[4] = 10, 20, 30
    var total = 0
    var i = 0
    while i < 4 {
      total = total + scores[i]
      i = i + 1
    }
    sum.text = total
    if total > 50 {
      verdict.text = "high"
    } elseif total > 20 {
      verdict.text = "middle"
    } else {
      verdict.text = "low"
    }
  ]]></script>
</mui>
```

What you see:

- The first label says "60", the sum of 10, 20, 30, and 0.
- The second label says "high", because 60 is more than 50.

## Run code later with `every` and `after`

`every(ms, "function")` calls a function again and again. `after(ms, "function")`
calls it once. Both give the name of the function as text. The time passes in
`mui_rt_tick()`, and a timer runs at most once per call, so call it often.

Works in: runtime and export.

<!-- snippet:timers -->
```html
<mui>
  <label id="clock" x="10" y="10">0</label>
  <label id="note" x="10" y="30"></label>
  <script type="tinyscript"><![CDATA[
    var seconds = 0
    func tick() {
      seconds = seconds + 1
      clock.text = seconds
    }
    func done() {
      note.text = "Done"
    }
    every(1000, "tick")
    after(3500, "done")
  ]]></script>
</mui>
```

What you see:

- The first label counts up by one each second: 1, 2, 3.
- After 3.5 seconds, the second label says "Done", and the counter goes on.

## Drive one element from another with `bind`

A binding runs its expression again when something it reads changes, and it
writes the result to the element on the left. You don't write any event code.
The runtime sees that the expression reads `level.value`, and it runs the
binding when the user moves the slider.

Works in: runtime and export. The rules that both follow are in
[Bindings in an export](RUNTIME_EXPORT.md).

<!-- snippet:slider-bind -->
```html
<mui>
  <slider id="level" x="10" y="10" w="100" h="14" min="0" max="100" value="30"/>
  <progress id="bar" x="10" y="34" w="100" h="10" value="30"/>
  <label id="percent" x="10" y="50">30</label>
  <script type="tinyscript"><![CDATA[
    bind bar.value = level.value
    bind percent.text = level.value
  ]]></script>
</mui>
```

What you see:

- The progress bar and the label start at 30.
- When you drag the slider, the bar and the label follow it.

## Keep a counter across pages with `store`

A page unloads when you leave it, and its variables go with it. The `store`
belongs to your firmware, so its values stay. A key that the store doesn't have
yet reads 0, so `store.visits + 1` counts from 1. This example needs a store
hook, which you set with `mui_rt_ts_set_store()`. The page `goto` and `back`
attributes need no script.

Works in: runtime and export.

<!-- snippet:store-counter -->
```html
<mui>
  <label id="shown" x="10" y="10">0</label>
  <button id="next" x="10" y="30" goto="store-counter-other">Other page</button>
  <script type="tinyscript"><![CDATA[
    var visits = store.visits + 1
    store.visits = visits
    shown.text = visits
  ]]></script>
</mui>
```

The button goes to this page, which returns with `back`:

<!-- snippet:store-counter-other -->
```html
<mui>
  <label x="10" y="10">The other page</label>
  <button id="return" x="10" y="30" back>Back</button>
</mui>
```

What you see:

- The first time that you show the page, the label says "1".
- When you tap "Other page" and then "Back", the page loads again, and the label
  says "2".

## Attach a handler with `on`

`on element.event { ... }` attaches a handler in a script, without an attribute.
It works at the top of the script and inside a function, an `if`, or a `while`.
The body sees global variables, not the local variables of the function that
attached it. A second `on` for the same element and event replaces the first.

Works in: runtime and export.

<!-- snippet:on-handlers -->
```html
<mui>
  <button id="a" x="10" y="10">A</button>
  <button id="b" x="60" y="10">B</button>
  <label id="out" x="10" y="40">-</label>
  <script type="tinyscript"><![CDATA[
    var count = 0
    func arm() {
      on a.click {
        count = count + 1
        out.text = count
      }
    }
    arm()
    on b.click {
      out.text = "B"
    }
  ]]></script>
</mui>
```

What you see:

- Each tap on A raises the label by one: 1, 2, and so on. The handler for A is
  attached inside the function `arm()`.
- When you tap B, the label says "B".

## Add and delete rows with a template

A template is text in braces. `$1` to `$9` hold the values that you pass to
`add()`. The method `list.add(row, n)` builds the element in `list`, and
`who.remove()` deletes the element that sent the event. An element that you
create has its own handlers, because the template names them.

Works in: runtime only, because of the `$1` slot. The export fills no slot in
`add()`, so a script that exports puts the changing part in a variable and sets
it after the `add`. Everything else in this example, `add` with a template,
`remove()`, and a handler that the template names, exports.

<!-- snippet:rows -->
```html
<mui>
  <button id="add" x="10" y="5" onclick="on_add">Add a row</button>
  <column id="list" x="10" y="30" w="140" h="80" gap="2"/>
  <script type="tinyscript"><![CDATA[
    var row = {<button id="r$1" onclick="on_del">Row $1 (tap to delete)</button>}
    var n = 0
    func on_add(who, event) {
      n = n + 1
      list.add(row, n)
    }
    func on_del(who, event) {
      who.remove()
    }
  ]]></script>
</mui>
```

What you see:

- Each tap on "Add a row" adds a button: "Row 1 (tap to delete)", then "Row 2
  (tap to delete)", and so on.
- When you tap a row, it disappears.

## Animate an element and change pages

`box.animate("x", 100, 300, "inout")` moves the element to x=100 in 300
milliseconds, and the last argument sets the easing. The attributes `goto` and
`back` change pages. A page that you return to loads again from its document,
so it starts from the beginning.

Works in: runtime and export.

<!-- snippet:animate-pages -->
```html
<mui>
  <panel id="box" x="10" y="10" w="20" h="20" bg="red"/>
  <button id="slide" x="10" y="50" onclick="on_slide">Slide</button>
  <button id="next" x="10" y="80" goto="animate-pages-next">Next page</button>
  <script type="tinyscript"><![CDATA[
    func on_slide(who, event) {
      box.animate("x", 100, 300, "inout")
    }
  ]]></script>
</mui>
```

The second page:

<!-- snippet:animate-pages-next -->
```html
<mui>
  <label x="10" y="10">The next page</label>
  <button id="return" x="10" y="30" back>Back</button>
</mui>
```

What you see:

- When you tap "Slide", the square moves to the right and stops at x=100.
- When you tap "Next page", the second page shows. When you tap "Back", the
  first page returns, and the square is at x=10 again.

## Call your C code with `call`

`call("name", argument)` runs a native function that your firmware registered
with `mui_rt_set_natives()`. A native takes a text argument and returns an
`int32_t`, which the script gets as the value of the call. In this example, the
firmware registers `backlight`, which sets the level and returns the old one.

```c
static int32_t backlight(const char *arg)
{
    int32_t before = level;
    level = atoi(arg);
    return before;
}
static const mui_rt_native_t native_backlight = { "backlight", backlight };
```

Works in: runtime and export.

<!-- snippet:call-native -->
```html
<mui>
  <slider id="level" x="10" y="10" w="100" h="14" min="0" max="100" value="80"/>
  <button id="apply" x="10" y="34" onclick="on_apply">Apply</button>
  <label id="was" x="10" y="64">-</label>
  <script type="tinyscript"><![CDATA[
    func on_apply(who, event) {
      var before = call("backlight", level.value)
      was.text = before
    }
  ]]></script>
</mui>
```

What you see:

- When you tap "Apply", the firmware sets the backlight to the value of the
  slider, 80.
- The label shows the old level that the function returned, 50.

## Handle a missing element

A script doesn't crash when it names an element that isn't there. `find("id")`
returns 0 for a missing element, and you can test for it. A function such as
`set()` that gets 0 writes a line to the log and returns. A bare name that
isn't a variable or an element stops the handler, and the log says why. The log
is the function that you give to `mui_rt_set_log()`.

Works in: runtime only. The text of the log lines comes from the runtime, and
an export reports errors its own way.

<!-- snippet:errors -->
```html
<mui>
  <label id="status" x="10" y="10">Ready</label>
  <button id="ok" x="10" y="30" onclick="on_ok">Try it</button>
  <script type="tinyscript"><![CDATA[
    func on_ok(who, event) {
      var ghost = find("nothing")
      if ghost = 0 {
        status.text = "no such element"
      }
      set(ghost, "text", "x")
      missing.text = "never runs"
      status.text = "never runs either"
    }
  ]]></script>
</mui>
```

What you see:

- When you tap "Try it", the label says "no such element".
- The log gets the line "set: no such element or property" for the call to
  `set()`, and a line about an unknown symbol for `missing`.
- The handler stops there, so the label doesn't change again.
