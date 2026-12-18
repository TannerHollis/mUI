# Tags and attributes reference

This page lists the tags and attributes that a document uses, and the table that tools read. For an introduction, see [Runtime guide](RUNTIME.md).

## The table of tags and properties

`mui_rt_schema.h` lists every tag, attribute, script member, and event as a
plain C table. The runtime tests check the table against the widgets, so you
can trust it. A tool such as mUI Studio reads this table and doesn't keep its
own list. To use it, add `rt/include` to your include path and compile
`rt/src/mui_rt_schema.c`. Then call `mui_rt_schema_count()` and
`mui_rt_schema_at()`. A row with the tag `*` applies to every tag.

Each row has a `kind`:

- **Attribute.** An attribute in the document.
- **Member.** A member that a script reads and writes, as in `title.text`.
- **Event.** An attribute that names a handler, such as `onclick`.
- **Rule.** A property that a rule in a `<style>` element can set. These rows
  have the tag `style`. They are `bg`, `color`, `radius`, `border`,
  `border-color`, and `shadow`, which are the same style attributes that an
  element has. A selector is a tag name or a `.class`, and the `class`
  attribute on an element, a list of class names separated by spaces, picks the
  rules.

The row of a **per-child attribute** has a `parent`, a list of tags separated by
commas. The attribute applies only to a child of one of them. The attributes
`grow`, `margin`, and `self` apply to a child of `row` or `column`, and `row`,
`col`, `row-span`, `col-span`, and `cell` apply to a child of `grid`. A row
with no `parent` applies to a child of any tag. The container tags are `row`,
`column`, and `grid`. There is no separate `flex` tag, because `row` and
`column` are the flex containers. Their attributes are `gap`, `padding`,
`justify`, `align`, `wrap`, and `autosize`, and a `grid` has `rows`, `cols`, and
`gap`. The `style` and `script` elements are in the table too, because a tool
must not offer them as a widget.

A test reads the runtime's source and checks that every attribute it reads is in
the table, so the table can't fall behind the code. A member can
be read-only or write-only. A script reads a button's `text`, a progress
`value`, and `opacity` only if `MUI_RT_PROPS_EXTRA` is 1, which is the default.
The lean size check sets it to 0.


## The attributes of each tag

The tables in this section are written from the schema table, not by hand, so
they list exactly what the runtime accepts. The `mui_rt_schema_md` tool in
`rt/tools` prints them, and a test named `schema_doc` fails if this page falls
behind the table. To update the page after you change the table, run
`mui_rt_schema_md docs/RUNTIME_TAGS.md -w`. The tags `mui`, `panel`,
`separator`, and `keyboard` have no attributes of their own.

**Default** is the value that the runtime uses when the attribute is absent. It is
empty when the style or the content decides, as for `bg`, or when there is none.
The default of `autosize` is true for a container inside a flex container when it
has no `w` and no `h`, and false in every other case. **Range** is the valid
values. A number outside its range becomes the nearest end of the range, without
a log line: `radius="300"` is 255, and `radius="-1"` is 0. Every number is kept
between -32768 and 32767 first, so `x="40000"` is 32767. A negative `w` or `h` makes
an empty element. The `value` of a
`slider` is also kept between `min` and `max`. The rows of kind **sends** list the events that a tag sends. The
attribute `onchange` or `onsubmit` runs only when its tag sends that event.
`onclick` works on every tag when `MUI_CFG_CLICK_UP` is on: it runs for a tap on
the element and for a click on an element inside it. A `goto` or `back` is a click
handler, so the same applies to it.

**What a child inherits.** A style belongs to the element that has it and to
every descendant that has none of its own. If a `panel` has `color`, `radius`,
`border`, or `shadow`, every label, button, and panel inside it that has no style
of its own draws with those values. An element with its own `bg`, `color`,
`radius`, `border`, or `shadow` starts from a copy of the style that it would
have inherited, and then it changes the values that it names. `class` and
`<style>` rules work on the element that matches them, and the style that they
make is inherited in the same way. The `font` attribute is not inherited. It sets
the font of that element only, so give it to each label, button, checkbox, or text
field. The attribute `bg` on a `panel` colors the panel and nothing below it,
because `bg` on other tags sets the fill color of the widget, and a panel must not
pass that down. The attribute `color` on a `panel` is the text color of the labels
and the check marks inside it, but not the label of a button, which a button
takes from its own `color`. The `hidden`, `disabled`, and `opacity` attributes
are not inherited by the style, but hiding or disabling a parent hides or
disables its children too.

**A panel with no box.** The value `bg="none"` on a `panel` makes it draw no
fill, border, or shadow. The panel still clips its children to its rectangle,
places them relative to its corner, lays them out, passes its style and
opacity down, and sends gestures to its callback. It never receives clicks,
with or without a box. Use it to group elements, as in `<panel bg="none">`, or
from a class, as in `.group { bg: none }`. It works on `panel` only. On every
other tag, `none` is not a color and the runtime ignores it. The core switch
`MUI_CFG_PANEL_NONE` (1 by default) controls it. If you set it to 0, as the
lean and packed size checks do, the runtime ignores `bg="none"` on a panel
too, with no log text, in the same way as for any other value that is not a
color. The switch costs 98 B of flash in the core and one byte of RAM in each
panel, and the runtime part costs a few bytes more.

**What a tag draws.** The attributes `bg`, `color`, `radius`, `border`,
`border-color`, and `shadow` change the style of the element, and each widget
draws only some of the style:

| Tag | Uses |
|---|---|
| `mui`, `row`, `column`, `grid` | Nothing: they draw nothing. |
| `panel`, `tab` | `bg` (or `none` on a panel: no box), `radius`, `border`, `border-color`, `shadow` |
| `dialog` | `radius`, `border`, `border-color`, `shadow`. `bg` has no effect. |
| `label` | `color`, `font` |
| `button` | `bg`, `color`, `radius`, `border`, `border-color`, `shadow`, `font` |
| `checkbox` | `bg` (the frame), `color` (the mark and the text), `font` |
| `toggle`, `slider` | `bg` (the fill and the knob) |
| `progress` | `bg` (the bar), `radius` |
| `textfield` | `bg` (the frame while it has focus), `color`, `font` |
| `tabview` | `bg` (the selected tab), `color` (the other titles) |
| `keyboard` | `bg` (a pressed key), `color` |
| `listbox` | `bg` (the selected row, and the frame while it has focus), `color`, `font` |
| `combobox` | `bg` (the arrow, and the frame while it has focus), `color`, `font` |
| `roller` | `bg` (the middle row, and the frame while it has focus), `color`, `font` |
| `radio` | `bg` (the circle), `color` (the text), `font` |
| `textarea` | `bg` (the frame while it has focus), `color`, `font` |
| `arc`, `spinner` | `bg` (the moving part) |
| `scrollbar` | `bg` (the thumb), `color` (the arrows), `radius` (the thumb) |
| `tooltip` | `color` (the box) |
| `chart` | `bg` (the first series), `color` (the second series). `colors` wins over both. |
| `scrollview` | Nothing: it draws nothing. |
| `separator`, `image` | Nothing from the style. |

Every tag takes `x`, `y`, `w`, `h`, `hidden`, `disabled`, and `opacity`, because
they belong to the element and not to the widget. A closed `dialog`, which is one
without `open="true"`, is a hidden label, so it takes those and nothing else. A
`w`, `h`, `x`, or `y` is a number of pixels, or a percentage such as `50%` of the
parent. A percentage of `opacity` is a percentage of 255.

<!-- schema:begin -->
### Every element

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `id` | attribute | text |  |  |  |
| `x` | attribute | size | `0` | `-32768..32767` |  |
| `y` | attribute | size | `0` | `-32768..32767` |  |
| `w` | attribute | size |  | `-32768..32767` |  |
| `h` | attribute | size |  | `-32768..32767` |  |
| `hidden` | attribute | boolean | `false` |  |  |
| `disabled` | attribute | boolean | `false` |  |  |
| `opacity` | attribute | number | `255` | `0..255` |  |
| `font` | attribute | text |  |  |  |
| `class` | attribute | text |  |  |  |
| `touch` | attribute | choice | `auto` |  | One of `auto,block,pass`. |
| `bg` | attribute | color |  | `none on a panel` |  |
| `color` | attribute | color |  |  |  |
| `radius` | attribute | number |  | `0..255` |  |
| `border` | attribute | number |  | `0..255` |  |
| `border-color` | attribute | color |  |  |  |
| `shadow` | attribute | number |  | `0..255` |  |
| `goto` | attribute | text |  |  |  |
| `back` | attribute | boolean | `false` |  |  |
| `onclick` | event | text |  |  |  |
| `onchange` | event | text |  |  |  |
| `onsubmit` | event | text |  |  |  |
| `x` | member | number |  |  |  |
| `y` | member | number |  |  |  |
| `w` | member | number |  |  |  |
| `h` | member | number |  |  |  |
| `hidden` | member | boolean |  |  |  |
| `enabled` | member | boolean |  |  |  |
| `opacity` | member | number |  |  |  |
| `grow` | attribute | number | `0` | `0..255` | Only in a child of `row,column`. |
| `margin` | attribute | number | `0` | `0..255` | Only in a child of `row,column`. |
| `self` | attribute | choice |  |  | One of `start,center,end,stretch`. Only in a child of `row,column`. |
| `row` | attribute | number | `0` | `0..255` | Only in a child of `grid`. |
| `col` | attribute | number | `0` | `0..255` | Only in a child of `grid`. |
| `row-span` | attribute | number | `1` | `1..255` | Only in a child of `grid`. |
| `col-span` | attribute | number | `1` | `1..255` | Only in a child of `grid`. |
| `cell` | attribute | choice | `fill` |  | One of `fill,center,left,right,top,bottom,top-left,top-right,bottom-left,bottom-right`. Only in a child of `grid`. |

### `label`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `align` | attribute | choice | `left` |  | One of `left,center,right`. |
| `wrap` | attribute | choice | `none` |  | One of `none,words,ellipsis`. |
| `text` | member | text |  |  |  |

### `button`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `text` | member | text |  |  |  |
| `click` | sends | | | | |

### `checkbox`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `text` | attribute | text |  |  |  |
| `checked` | attribute | boolean | `false` |  |  |
| `checked` | member | boolean |  |  |  |
| `change` | sends | | | | |

### `toggle`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `on` | attribute | boolean | `false` |  |  |
| `checked` | member | boolean |  |  |  |
| `change` | sends | | | | |

### `slider`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `min` | attribute | number | `0` | `-32768..32767` |  |
| `max` | attribute | number | `100` | `-32768..32767` |  |
| `value` | attribute | number | `min` | `min..max` |  |
| `value` | member | number |  |  |  |
| `change` | sends | | | | |

### `progress`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `value` | attribute | number | `0` | `0..100` |  |
| `value` | member | number |  |  |  |

### `textfield`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `capacity` | attribute | number | `64` | `1..4095` |  |
| `text` | attribute | text |  |  |  |
| `text` | member | text |  |  |  |
| `change` | sends | | | | |
| `submit` | sends | | | | |

### `image`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `src` | attribute | text |  |  |  |

### `row`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `gap` | attribute | number | `0` | `0..255` |  |
| `padding` | attribute | number | `0` | `0..255` |  |
| `justify` | attribute | choice | `start` |  | One of `start,center,end,between,around`. |
| `align` | attribute | choice | `start` |  | One of `start,center,end,stretch`. |
| `wrap` | attribute | boolean | `false` |  |  |
| `autosize` | attribute | boolean |  |  |  |

### `column`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `gap` | attribute | number | `0` | `0..255` |  |
| `padding` | attribute | number | `0` | `0..255` |  |
| `justify` | attribute | choice | `start` |  | One of `start,center,end,between,around`. |
| `align` | attribute | choice | `start` |  | One of `start,center,end,stretch`. |
| `wrap` | attribute | boolean | `false` |  |  |
| `autosize` | attribute | boolean |  |  |  |

### `grid`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `rows` | attribute | text |  |  |  |
| `cols` | attribute | text |  |  |  |
| `gap` | attribute | number | `0` | `0..255` |  |

### `tabview`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `selected` | attribute | number | `0` | `0..255` |  |
| `selected` | member | number |  |  |  |
| `change` | sends | | | | |

### `tab`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `title` | attribute | text |  |  |  |

### `listbox`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `items` | attribute | text |  |  |  |
| `selected` | attribute | number | `-1` | `-1..31` |  |
| `selected` | member | number |  |  |  |
| `change` | sends | | | | |
| `click` | sends | | | | |

### `combobox`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `items` | attribute | text |  |  |  |
| `selected` | attribute | number | `-1` | `-1..31` |  |
| `selected` | member | number |  |  |  |
| `change` | sends | | | | |

### `roller`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `items` | attribute | text |  |  |  |
| `selected` | attribute | number | `0` | `0..31` |  |
| `selected` | member | number |  |  |  |
| `change` | sends | | | | |

### `radio`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `text` | attribute | text |  |  |  |
| `group` | attribute | number | `0` | `0..255` |  |
| `checked` | attribute | boolean | `false` |  |  |
| `checked` | member | boolean |  |  |  |
| `change` | sends | | | | |

### `textarea`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `capacity` | attribute | number | `128` | `1..4095` |  |
| `text` | attribute | text |  |  |  |
| `change` | sends | | | | |

### `arc`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `min` | attribute | number | `0` | `-32768..32767` |  |
| `max` | attribute | number | `100` | `-32768..32767` |  |
| `value` | attribute | number | `min` | `min..max` |  |
| `width` | attribute | number |  | `0..255` |  |
| `readonly` | attribute | boolean | `false` |  |  |
| `value` | member | number |  |  |  |
| `change` | sends | | | | |

### `spinner`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `period` | attribute | number | `1000` | `1..65535` |  |

### `scrollbar`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `for` | attribute | text |  |  |  |
| `total` | attribute | number | `100` | `0..32767` |  |
| `page` | attribute | number | `10` | `0..32767` |  |
| `value` | attribute | number | `0` | `0..32767` |  |
| `value` | member | number |  |  |  |
| `change` | sends | | | | |

### `tooltip`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `for` | attribute | text |  |  |  |
| `text` | attribute | text |  |  |  |
| `delay` | attribute | number | `500` | `0..65535` |  |

### `chart`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `values` | attribute | text |  |  |  |
| `colors` | attribute | text |  |  |  |
| `type` | attribute | choice | `line` |  | One of `line,bar`. |
| `points` | attribute | number |  | `2..1024` |  |
| `min` | attribute | number | `0` | `-32768..32767` |  |
| `max` | attribute | number | `100` | `-32768..32767` |  |
| `grid` | attribute | number | `0` | `0..255` |  |

### `mui`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `theme` | attribute | choice |  |  | One of `light,dark,mono,mui-light,mui-dark`. |

### `dialog`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `title` | attribute | text |  |  |  |
| `message` | attribute | text |  |  |  |
| `buttons` | attribute | text | `OK` |  |  |
| `open` | attribute | boolean | `false` |  |  |
| `onchoice` | event | text |  |  |  |
| `choice` | member | number |  |  | A script can only read it. |
| `click` | sends | | | | |

### `style`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `bg` | style rule | color |  |  |  |
| `color` | style rule | color |  |  |  |
| `radius` | style rule | number |  |  |  |
| `border` | style rule | number |  |  |  |
| `border-color` | style rule | color |  |  |  |
| `shadow` | style rule | number |  |  |  |

### `script`

| Name | Kind | Type | Default | Range | Notes |
|---|---|---|---|---|---|
| `type` | attribute | choice |  |  | One of `muis`. |

<!-- schema:end -->

## Tabs, dialogs, and the keyboard

Three more tags need their widget, `MUI_USE_TABVIEW`, `MUI_USE_DIALOG`, or
`MUI_USE_KEYBOARD`, and your firmware registers them with `mui_rt_register()`.

```html
<tabview id="tabs" w="200" h="120" selected="1" onchange="on_tab">
  <tab title="Home"><label>Welcome</label></tab>
  <tab title="Settings"><toggle id="dark"/></tab>
</tabview>
<keyboard y="130"/>
<dialog id="ask" title="Save?" message="Keep your changes?" buttons="Cancel,Save" onchoice="on_pick"/>
```

- **`tabview` and `tab`.** A `tab` is a page, so the elements inside it are the
  content of the page. A `tab` works only inside a `tabview`, and its `title` is
  the text on the tab. The `selected` attribute on the `tabview` is the index of
  the tab that shows first, and it starts at 0. The `onchange` handler runs when
  the user picks a tab. A script reads and writes `tabs.selected`.
- **`keyboard`.** It has no attributes of its own, only the position and size
  that every element has. It sends its keys to the element that has the focus.
- **`dialog`.** The attributes are `title`, `message`, and `buttons`, which is a
  list separated by commas, such as `buttons="Cancel,Save"`. At most 6 buttons
  fit, and the default is `OK`. A dialog is a popup that deletes itself when the
  user answers, so a dialog is closed when the document loads. It opens when it
  has `open="true"`. A script opens one by adding a template that holds
  it, for example `template("Confirm")`. The `onchoice` handler runs
  when the user answers. A `muis` script
  reads `self->choice`, the number of the button, starting at 0, or -1 for Esc. A dialog belongs to the
  page that opened it, so it closes when that page unloads, for example when you
  navigate to another page.

To draw every dialog open, for example in a designer, call
`mui_rt_set_preview(true)` before you load a screen.


## Lay out a document

Without a layout tag, every element sits at its `x` and `y`. Three tags place
their children for you.

```html
<column padding="14" gap="10">
  <label>Title</label>
  <row w="452" h="34" gap="10" align="center">
    <button>Back</button>
    <label grow="1">Takes the space that is left</label>
    <button>Next</button>
  </row>
  <grid w="300" h="64" rows="28,28" cols="140,1fr" gap="8">
    <label row="0" col="0">Name</label>
    <textfield row="0" col="1"/>
  </grid>
</column>
```

`<row>` and `<column>` are flex containers. They lay out their children in the
order that the document lists them. A container fills its parent unless you give
it a size. A container inside another container fits its content instead,
unless you give it a `w` or a `h`, or set `autosize="false"`.

| Attribute | Values |
|---|---|
| `gap`, `padding` | Pixels between children, and inside the edge. |
| `justify` | `start`, `center`, `end`, `between`, `around`. Where the children sit along the container. |
| `align` | `start`, `center`, `end`, `stretch`. Where they sit across it. |
| `wrap` | Starts a new line when a child doesn't fit. |
| `autosize` | Sizes the container to fit its children. |

A child of a flex container can set `grow` (a share of the space that is left),
`margin` (pixels on every side), and `self` (`start`, `center`, `end`, or
`stretch`, to override the container's `align`).

`<grid>` takes `rows` and `cols`: lists of tracks, where `40` is 40 pixels and
`2fr` is two shares of the space that is left. A child of a grid sets `row` and
`col`, optionally `row-span` and `col-span`, and `cell` to say how it sits in
its cells (`fill`, `center`, `left`, `right`, `top`, `bottom`, `top-left`,
`top-right`, `bottom-left`, or `bottom-right`). A grid has up to 16 rows and 16
columns, and the compiler ignores the tracks after that.

Percentages such as `w="100%"` are a share of the parent's whole size, before
its padding. Give a child inside a padded container an exact size.
