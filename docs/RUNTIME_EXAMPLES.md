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

Each document is a screen file. A build step on your computer compiles the
screens and their scripts into a bundle, which mUI Studio does when you export.
`examples/runtime/bundle.h` shows the steps in code. The firmware then starts
the scripts and shows the first screen:

```c
mui_rt_register(tags, tag_count);             /* the tags that your documents use */
mui_bundle_open(&bundle, &file);
mui_rt_set_bundle(&bundle);
mui_rt_sc_start(&bundle, &config);            /* the scripts and their memory */
mui_rt_navigate("label-button");              /* the screen to show first */

for (;;) {                                    /* the main loop */
    mui_tick(ms);                             /* animations */
    mui_rt_tick(ms);                          /* timers, screen changes, and bindings */
    mui_refresh();                            /* drawing */
}
```

Each example says where it works. **Runtime and export** means that it works in
the runtime and in the C that Studio exports. **Runtime only** means that the
export doesn't support it.

## Update a label from a button

A handler is a function that can take the element that sent the event. Every
element id is a name, so `status->text = "Started";` sets the text of the label
with `id="status"`.

Works in: runtime and export.

<!-- snippet:label-button -->
```html
<mui>
  <label id="status" x="10" y="10">Ready</label>
  <button x="10" y="30" onclick="on_go">Start</button>
  <script type="muis"><![CDATA[
    void on_go(button *self) {
      status->text = "Started";
      self->enabled = false;
    }
  ]]></script>
</mui>
```

What you see:

- The label says "Ready".
- When you tap the button, the label says "Started", and the button is disabled.

## Show and hide with a toggle

The member `hidden` shows and hides an element. The attribute `hidden` starts
the panel hidden.

Works in: runtime and export.

<!-- snippet:toggle-details -->
```html
<mui>
  <toggle id="sw" x="10" y="10" onchange="on_sw"/>
  <panel id="details" x="10" y="40" w="120" h="40" hidden>
    <label x="4" y="4">The details</label>
  </panel>
  <script type="muis"><![CDATA[
    void on_sw(toggle *self) { details->hidden = !self->checked; }
  ]]></script>
</mui>
```

What you see:

- The panel starts hidden.
- When you switch the toggle on, the panel appears. When you switch it off, the
  panel hides again.

## Use arrays, conditions, and loops

An array has a fixed length, and the items that you don't set are 0. `len()`
gives the length.

Works in: runtime and export.

<!-- snippet:arrays-loops -->
```html
<mui>
  <label id="sum" x="10" y="10">0</label>
  <label id="verdict" x="10" y="30"></label>
  <button id="run" x="10" y="50" onclick="on_run">Add up</button>
  <script type="muis"><![CDATA[
    void on_run(button *self) {
      int scores[4] = { 10, 20, 30 };
      int total = 0;
      for (int i = 0; i < len(scores); i++) total += scores[i];
      char text[8];
      format(text, "%d", total);
      sum->text = text;
      verdict->text = total > 50 ? "high" : total > 20 ? "middle" : "low";
    }
  ]]></script>
</mui>
```

What you see:

- When you tap "Add up", the first label says "60".
- The second label says "high", because 60 is more than 50.

## Run code later with `every` and `after`

`every(ms, function)` calls a function again and again. `after(ms, function)`
calls it once. The time passes in `mui_rt_tick()`, and a timer runs at most
once per call, so call it often.

Works in: runtime and export.

<!-- snippet:timers -->
```html
<mui>
  <label id="clock" x="10" y="10">0</label>
  <label id="note" x="10" y="30"></label>
  <button id="start" x="10" y="50" onclick="on_start">Start</button>
  <script type="muis"><![CDATA[
    static int seconds = 0;
    void tick(void) {
      char text[8];
      seconds += 1;
      format(text, "%d", seconds);
      clock->text = text;
    }
    void done(void) { note->text = "Done"; }
    void on_start(button *self) {
      self->enabled = false;
      every(1000, tick);
      after(3500, done);
    }
  ]]></script>
</mui>
```

What you see:

- After you tap "Start", the first label counts up by one each second.
- After 3.5 seconds, the second label says "Done", and the counter goes on.

## Drive one element from another with `bind`

A binding keeps a member equal to an expression. To show a number in a label,
format it in an `onchange` handler.

Works in: runtime and export. The rules that both follow are in
[Bindings in an export](RUNTIME_EXPORT.md).

<!-- snippet:slider-bind -->
```html
<mui>
  <slider id="level" x="10" y="10" w="100" h="14" min="0" max="100" value="30" onchange="on_level"/>
  <progress id="bar" x="10" y="34" w="100" h="10" value="30"/>
  <label id="percent" x="10" y="50">30</label>
  <script type="muis"><![CDATA[
    bind bar->value = level->value;
    void on_level(slider *self) {
      char text[8];
      format(text, "%d", self->value);
      percent->text = text;
    }
  ]]></script>
</mui>
```

What you see:

- The progress bar and the label start at 30.
- When you drag the slider, the bar and the label follow it.

## Keep a counter with `persist`

A `persist` variable is saved by the `save` function that you give the engine,
and loaded by `load`. The binding shows the saved value when the screen opens.
The page `goto` and `back` attributes need no script.

Works in: runtime and export.

<!-- snippet:store-counter -->
```html
<mui>
  <progress id="shown" x="10" y="10" w="100" h="10"/>
  <button id="count" x="10" y="30" onclick="on_count">Count</button>
  <button id="next" x="70" y="30" goto="store-counter-other">Other page</button>
  <script type="muis"><![CDATA[
    persist int visits;                  // saved through your `load` and `save`
    bind shown->value = visits;          // also shows the saved value on open
    void on_count(button *self) { visits += 10; }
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

- The bar starts empty.
- When you tap "Count", the bar fills by 10.
- When you tap "Other page" and then "Back", the bar keeps its value.

## Add and delete rows with a template

A template is a screen with one element. You design it once, in Studio or in a
file of its own, and the bundle gives it a name, here `Row`. `template("Row",
list)` adds a copy to `list` and returns it, so the script can set its text.
`self->remove()` deletes the element that sent the event.

The template:

<!-- snippet:row -->
```html
<mui>
  <button onclick="on_del">Row</button>
</mui>
```

The screen:

<!-- snippet:rows -->
```html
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

What you see:

- Each tap on "Add a row" adds a button: "Row 1 (tap to delete)", then "Row 2
  (tap to delete)", and so on.
- When you tap a row, it disappears.

## Animate an element and change pages

`box->animate("x", 100, 300, "inout");` moves the element to x=100 in 300
milliseconds, and the last argument sets the easing.
The attributes `goto` and `back` change pages. A page that you return to loads
again from its screen, so it starts from the beginning.

Works in: runtime and export.

<!-- snippet:animate-pages -->
```html
<mui>
  <panel id="box" x="10" y="10" w="20" h="20" bg="red"/>
  <button id="slide" x="10" y="50" onclick="on_slide">Slide</button>
  <button id="next" x="10" y="80" goto="animate-pages-next">Next page</button>
  <script type="muis"><![CDATA[
    void on_slide(button *self) { box->animate("x", 100, 300, "inout"); }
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

## Run code when a screen opens and closes

A screen's script can have `void on_open(void)` and `void on_close(void)`. The
first runs each time the screen loads, and the second before it goes away.

Works in: runtime and export.

<!-- snippet:open-close -->
```html
<mui>
  <label id="note" x="10" y="10"></label>
  <button x="10" y="30" goto="open-close-next">Next page</button>
  <script type="muis"><![CDATA[
    static int visits = 0;
    static int left = 0;
    void on_open(void) {
      char text[32];
      visits += 1;
      format(text, "Visit %d, left %d", visits, left);
      note->text = text;
    }
    void on_close(void) { left += 1; }
  ]]></script>
</mui>
```

The second page:

<!-- snippet:open-close-next -->
```html
<mui>
  <button id="return" x="10" y="30" back>Back</button>
</mui>
```

What you see:

- The first time, the label says "Visit 1, left 0".
- When you tap "Next page" and then "Back", it says "Visit 2, left 1".

## Attach and detach a handler

`e->on("click", f)` makes `f` the handler of an event, and `e->off("click")`
removes it. The events are `"click"`, `"change"`, and `"submit"`. `e->get(name)`
and `e->set(name, value)` reach a number member whose name is in a variable.

Works in: runtime and export.

<!-- snippet:attach -->
```html
<mui>
  <button id="a" x="10" y="10">A</button>
  <button id="stop" x="60" y="10" onclick="on_stop">Stop</button>
  <label id="out" x="10" y="40">-</label>
  <slider id="level" x="10" y="60" w="100" h="14" min="0" max="100" value="30"/>
  <script type="muis"><![CDATA[
    static int count = 0;
    void on_a(button *self) {
      char text[8];
      count += 1;
      format(text, "%d", count);
      out->text = text;
    }
    void on_open(void) { a->on("click", on_a); }
    void on_stop(button *self) {
      a->off("click");
      char member[8];
      strcpy(member, "value");              // a name that the script builds
      level->set(member, level->get(member) + count);
    }
  ]]></script>
</mui>
```

What you see:

- Each tap on A raises the label by one.
- After you tap "Stop", A does nothing, and the slider moves up by the count.

## Fill a list and a chart

`items()` replaces the rows of a list box, roller, or combo box, with `|` between
them. A chart takes new values with `push()` and `set_point()`, and `point()`
reads one. `focus()` moves the keyboard and encoder focus.

Works in: runtime and export.

<!-- snippet:lists -->
```html
<mui>
  <listbox id="pumps" x="10" y="10" w="80" h="60" items="A|B"/>
  <chart id="history" x="100" y="10" w="50" h="40" points="4" min="0" max="100"/>
  <button id="load" x="10" y="80" onclick="on_load">Load</button>
  <label id="out" x="60" y="80">-</label>
  <script type="muis"><![CDATA[
    void on_load(button *self) {
      char rows[32];
      format(rows, "Pump %d|Pump %d|Pump %d", 1, 2, 3);
      pumps->items(rows);
      pumps->selected = 2;
      history->set_point(0, 0, 40);
      history->push(0, 70);
      char text[16];
      format(text, "%d", history->point(0, 3));
      out->text = text;
      pumps->focus();
    }
  ]]></script>
</mui>
```

What you see:

- When you tap "Load", the list shows three pumps with the third one selected,
  and the label shows the chart's last value, 70.

## Read a dialog's button

A dialog's `choice` is -1 until the user presses a button, and then the number of
that button, starting at 0. Read it in the `onchoice` handler: the dialog deletes
itself when the user answers, and after that, or for a dialog that isn't open,
reading `choice` stops the handler with an error.

Works in: runtime and export.

<!-- snippet:dialog-choice -->
```html
<mui>
  <label id="seen" x="10" y="10">-</label>
  <label id="out" x="10" y="30">-</label>
  <button x="10" y="50" onclick="on_who">Who</button>
  <dialog id="ask" title="Save?" buttons="No,Yes" open="true" onchoice="on_pick"/>
  <script type="muis"><![CDATA[
    void on_open(void) { char t[4]; format(t, "%d", ask->choice); seen->text = t; }
    void on_pick(dialog *self) { char t[4]; format(t, "%d", self->choice); out->text = t; }
    void on_who(button *self) {
      if (event_source() == NULL) out->text = "no id";
    }
  ]]></script>
</mui>
```

What you see:

- The top label shows -1. When you tap "Yes", the second label shows 1.
- When you tap "Who", the label shows "no id", because `event_source()` returns
  `NULL` for an element without an `id`.

## Call your C code with `call`

To call C from a script, declare a `board` function. In `muis` there is no
`call()`. The compiler checks the arguments, and they keep their types.

```c
board int backlight(int percent);             /* in the board file */
```

```c
int32_t board_backlight(int32_t percent)      /* you write this */
{
    int32_t before = level;
    level = percent;
    return before;
}
```

`mui_board_api` writes the C that joins the two.

Works in: runtime and export.

<!-- snippet:call-native -->
```html
<mui>
  <slider id="level" x="10" y="10" w="100" h="14" min="0" max="100" value="80"/>
  <button id="apply" x="10" y="34" onclick="on_apply">Apply</button>
  <label id="was" x="10" y="64">-</label>
  <script type="muis"><![CDATA[
    void on_apply(button *self) {
      char text[8];
      format(text, "%d", backlight(level->value));   // your C function
      was->text = text;
    }
  ]]></script>
</mui>
```

What you see:

- When you tap "Apply", the firmware sets the backlight to the value of the
  slider, 80.
- The label shows the old level that the function returned, 50.

## Handle a missing element

`find("id")` returns `NULL` for a missing element, and you can test for it. A
script that uses a `NULL` element stops the function that runs, and the log says
why. The log is the function that you give to `mui_rt_set_log()`.

Works in: runtime only. An export reports errors its own way.

<!-- snippet:errors -->
```html
<mui>
  <label id="status" x="10" y="10">Ready</label>
  <button id="ok" x="10" y="30" onclick="on_ok">Try it</button>
  <script type="muis"><![CDATA[
    void on_ok(button *self) {
      label *ghost = (label *)find("nothing");
      if (ghost == NULL) status->text = "no such element";
      ghost->text = "never runs";         // stops the function, and logs why
      status->text = "never runs either";
    }
  ]]></script>
</mui>
```

What you see:

- When you tap "Try it", the label says "no such element".
- The log gets a line that names `on_ok`.
- The function stops there, so the label doesn't change again.
