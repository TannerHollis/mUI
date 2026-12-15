# Tags and attributes reference

This page lists the tags and attributes that a document uses, and the table that tools read. For an introduction, see [Runtime guide](RUNTIME.md).

## The table of tags and properties

`mg_rt_schema.h` lists every tag, attribute, script member, and event as a
plain C table. The runtime tests check the table against the widgets, so you
can trust it. A tool such as mgui Studio reads this table and doesn't keep its
own list. To use it, add `rt/include` to your include path and compile
`rt/src/mg_rt_schema.c`. Then call `mg_rt_schema_count()` and
`mg_rt_schema_at()`. A row with the tag `*` applies to every tag.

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
`value`, and `opacity` only if `MG_RT_PROPS_EXTRA` is 1, which is the default.
The lean size check sets it to 0.


## The attributes of each tag

The tables in this section are written from the schema table, not by hand, so
they list exactly what the runtime accepts. The `mg_rt_schema_md` tool in
`rt/tools` prints them, and a test named `schema_doc` fails if this page falls
behind the table. To update the page after you change the table, run
`mg_rt_schema_md docs/RUNTIME_TAGS.md -w`. The tags `mgui`, `panel`,
`separator`, and `keyboard` have no attributes of their own.

<!-- schema:begin -->
### Every element

| Name | Kind | Type | Notes |
|---|---|---|---|
| `id` | attribute | text |  |
| `x` | attribute | size |  |
| `y` | attribute | size |  |
| `w` | attribute | size |  |
| `h` | attribute | size |  |
| `hidden` | attribute | boolean |  |
| `disabled` | attribute | boolean |  |
| `opacity` | attribute | number |  |
| `font` | attribute | text |  |
| `class` | attribute | text |  |
| `bg` | attribute | color |  |
| `color` | attribute | color |  |
| `radius` | attribute | number |  |
| `border` | attribute | number |  |
| `border-color` | attribute | color |  |
| `shadow` | attribute | number |  |
| `goto` | attribute | text |  |
| `back` | attribute | boolean |  |
| `onclick` | event | text |  |
| `onchange` | event | text |  |
| `onsubmit` | event | text |  |
| `x` | member | number |  |
| `y` | member | number |  |
| `w` | member | number |  |
| `h` | member | number |  |
| `hidden` | member | boolean |  |
| `enabled` | member | boolean |  |
| `opacity` | member | number |  |
| `grow` | attribute | number | Only in a child of `row,column`. |
| `margin` | attribute | number | Only in a child of `row,column`. |
| `self` | attribute | choice | One of `start,center,end,stretch`. Only in a child of `row,column`. |
| `row` | attribute | number | Only in a child of `grid`. |
| `col` | attribute | number | Only in a child of `grid`. |
| `row-span` | attribute | number | Only in a child of `grid`. |
| `col-span` | attribute | number | Only in a child of `grid`. |
| `cell` | attribute | choice | One of `fill,center,left,right,top,bottom,top-left,top-right,bottom-left,bottom-right`. Only in a child of `grid`. |

### `label`

| Name | Kind | Type | Notes |
|---|---|---|---|
| `align` | attribute | choice | One of `left,center,right`. |
| `wrap` | attribute | choice | One of `none,words,chars`. |
| `text` | member | text |  |

### `button`

| Name | Kind | Type | Notes |
|---|---|---|---|
| `text` | member | text |  |

### `checkbox`

| Name | Kind | Type | Notes |
|---|---|---|---|
| `text` | attribute | text |  |
| `checked` | attribute | boolean |  |
| `checked` | member | boolean |  |

### `toggle`

| Name | Kind | Type | Notes |
|---|---|---|---|
| `on` | attribute | boolean |  |
| `checked` | member | boolean |  |

### `slider`

| Name | Kind | Type | Notes |
|---|---|---|---|
| `min` | attribute | number |  |
| `max` | attribute | number |  |
| `value` | attribute | number |  |
| `value` | member | number |  |

### `progress`

| Name | Kind | Type | Notes |
|---|---|---|---|
| `value` | attribute | number |  |
| `value` | member | number |  |

### `textfield`

| Name | Kind | Type | Notes |
|---|---|---|---|
| `capacity` | attribute | number |  |
| `text` | attribute | text |  |
| `text` | member | text |  |

### `image`

| Name | Kind | Type | Notes |
|---|---|---|---|
| `src` | attribute | text |  |

### `row`

| Name | Kind | Type | Notes |
|---|---|---|---|
| `gap` | attribute | number |  |
| `padding` | attribute | number |  |
| `justify` | attribute | choice | One of `start,center,end,between,around`. |
| `align` | attribute | choice | One of `start,center,end,stretch`. |
| `wrap` | attribute | boolean |  |
| `autosize` | attribute | boolean |  |

### `column`

| Name | Kind | Type | Notes |
|---|---|---|---|
| `gap` | attribute | number |  |
| `padding` | attribute | number |  |
| `justify` | attribute | choice | One of `start,center,end,between,around`. |
| `align` | attribute | choice | One of `start,center,end,stretch`. |
| `wrap` | attribute | boolean |  |
| `autosize` | attribute | boolean |  |

### `grid`

| Name | Kind | Type | Notes |
|---|---|---|---|
| `rows` | attribute | text |  |
| `cols` | attribute | text |  |
| `gap` | attribute | number |  |

### `tabview`

| Name | Kind | Type | Notes |
|---|---|---|---|
| `selected` | attribute | number |  |
| `selected` | member | number |  |

### `tab`

| Name | Kind | Type | Notes |
|---|---|---|---|
| `title` | attribute | text |  |

### `dialog`

| Name | Kind | Type | Notes |
|---|---|---|---|
| `title` | attribute | text |  |
| `message` | attribute | text |  |
| `buttons` | attribute | text |  |
| `open` | attribute | boolean |  |
| `onchoice` | event | text |  |
| `choice` | member | number | A script can only read it. |

### `style`

| Name | Kind | Type | Notes |
|---|---|---|---|
| `bg` | style rule | color |  |
| `color` | style rule | color |  |
| `radius` | style rule | number |  |
| `border` | style rule | number |  |
| `border-color` | style rule | color |  |
| `shadow` | style rule | number |  |

### `script`

| Name | Kind | Type | Notes |
|---|---|---|---|
| `type` | attribute | choice | One of `tinyscript`. |

<!-- schema:end -->

## Tabs, dialogs, and the keyboard

Three more tags need their widget, `MG_USE_TABVIEW`, `MG_USE_DIALOG`, or
`MG_USE_KEYBOARD`, and your firmware registers them with `mg_rt_register()`.

```xml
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
  has `open="true"`. A script opens one by adding it with
  `append("", "<dialog open=\"true\" .../>")`. The `onchoice` handler runs
  when the user answers. Inside it, `who.choice` is the number of the button,
  starting at 0, and -1 means that the user pressed Esc. A dialog belongs to the
  page that opened it, so it closes when that page unloads, for example when you
  navigate to another page.

To draw every dialog open, for example in a designer, call
`mg_rt_set_preview(true)` before `mg_rt_load()`.


## Lay out a document

Without a layout tag, every element sits at its `x` and `y`. Three tags place
their children for you.

```xml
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
`top-right`, `bottom-left`, or `bottom-right`). A grid has up to
`MG_RT_GRID_TRACKS` rows and columns.

Percentages such as `w="100%"` are a share of the parent's whole size, before
its padding. Give a child inside a padded container an exact size.
