# Widgets and style

This chapter shows which widgets mUI has, how to arrange them, and how to change the way they look and move. It explains the choices. The
[porting guide](../PORTING.md) has the functions for each feature.

> **In this chapter:** You learn the following:
>
> - Which widget fits which job.
> - When to use fixed positions, a flex container, or a grid.
> - How styles work, and which presets exist.
> - How to animate a widget.
> - How to leave out what you don't use.

## The widgets

mUI has 26 widgets. The following picture shows many of them in the light and the dark preset.

![The same set of widgets on a light and on a dark background: buttons, checkboxes, radio buttons, toggles, a slider, a progress bar, a list, an arc, a spinner, a roller, tabs, and a chart.](images/06-widgets.png "Widgets in the light and dark presets")

### Show something

The following widgets display information:

| Widget | What it shows |
| --- | --- |
| Label | Text, on one line or wrapped |
| Image | A picture, a tinted icon, or a frame that fits any size |
| Progress bar | A value from 0 to 100 |
| Chart | Lines or bars, with up to three series by default |
| Spinner | That something is busy |
| Separator | A line between groups |
| Tooltip | A hint when the pointer rests on a widget |

### Let the user act

The following widgets take input. The last column shows the events that they send.

| Widget | What the user does | Events |
| --- | --- | --- |
| Button | Starts an action | `MUI_EV_CLICKED` |
| Toggle, checkbox | Turns something on or off | `MUI_EV_CHANGED` |
| Radio button | Chooses one of a few options that are all visible | `MUI_EV_CHANGED` |
| Slider, arc | Sets a value by dragging | `MUI_EV_CHANGED` |
| List box | Chooses a row | `MUI_EV_CHANGED`, `MUI_EV_CLICKED` |
| Combo box, roller | Chooses one item in little space | `MUI_EV_CHANGED` |
| Text field | Types one line | `MUI_EV_CHANGED`, `MUI_EV_SUBMIT` |
| Text area | Types several lines | `MUI_EV_CHANGED` |
| Keyboard | Types on the display. The keys go to the widget that has the focus. | None |
| Scrollbar | Moves a scroll view, or a value of your own | `MUI_EV_CHANGED` |

### Hold other widgets

The following widgets are containers:

| Widget | What it does |
| --- | --- |
| Panel | Draws a box behind its children, or only groups them |
| Flex container | Puts its children in a row or a column |
| Grid | Puts its children in cells |
| Scroll view | Shows a part of content that is larger |
| Tab view | Shows one page at a time |
| Dialog | Asks a question above everything else |

## Arrange widgets

You can place widgets in three ways.

**Fixed positions** are the default. Call `mui_obj_set_pos()` and `mui_obj_set_size()`. They fit a product with one display and texts that don't change.

**A flex container** arranges its children in the order that you created them. A child with a `grow` value takes the space that is left. Use it for toolbars and
lists, and for texts whose width you don't know:

```c
mui_obj_t *bar = mui_flex_create(mui_screen(), MUI_FLEX_ROW);
mui_obj_set_size(bar, 240, 30);
mui_flex_set_gap(bar, 4);
mui_flex_set_align(bar, MUI_FLEX_ALIGN_CENTER);

mui_button_create(bar, "Back");
mui_obj_t *title = mui_label_create(bar, "Settings");
mui_flex_item(title, 1, 0, MUI_FLEX_SELF_AUTO);        /* takes all the spare width */
mui_button_create(bar, "Save");
```

**A grid** has rows and columns that you size in pixels or in shares of the rest. Use it for forms and keypads:

```c
static const int16_t rows[] = { 24, 24, MUI_FR(1) };    /* two fixed rows, and the rest */
static const int16_t cols[] = { 80, MUI_FR(1) };

mui_obj_t *form = mui_grid_create(mui_screen(), rows, 3, cols, 2);
mui_grid_set_gap(form, 4);
mui_grid_place(mui_label_create(form, "Name"), 0, 0, MUI_ALIGN_LEFT);
mui_grid_place(mui_textfield_create(form, 32), 0, 1, MUI_ALIGN_FILL);
```

The grid keeps a pointer to both arrays, so make them `static`.

## Styles

A *style* is a structure with the colors, the corner radius, the font, and the shape options that widgets draw with. The global style applies to every object. Set its font
before you create widgets, because a label and a button take their size from their text:

```c
mui_style_mui_dark();                   /* a preset. It keeps the font. */
mui_style()->font = &my_font;
```

### Presets

The following table lists the presets.

| Function | Look |
| --- | --- |
| `mui_style_light()`, `mui_style_dark()` | Neutral grays with a blue accent |
| `mui_style_mono()` | Black and white only. It is the default of a 1-bit build. |
| `mui_style_mui_light()`, `mui_style_mui_dark()` | The colors of the mUI icon: cream, blue, and magenta |

The following picture shows the two mUI presets in color.

![The same widgets on cream and on dark blue-gray, with blue accents and a magenta button that has the focus.](images/06-mui-styles.png "The mUI presets in color")

The mUI presets adapt to the format of the build. A grayscale build uses grays with the same brightness, and a 1-bit build uses black and white.

![The same widgets in grays. On the dark side, the panels have the color of the background.](images/06-mui-gray.png "The mUI presets with 16 grays")

> **Limitation:** With 16 grays, the dark mUI preset draws a panel and the background in the same gray, so the edge of a panel isn't visible. To
> show it, give the panel a border.

### Style one object

To give one object another look, copy the global style, change the copy, and attach it. The objects inside it use it too:

```c
static mui_style_t warning;
warning = *mui_style();
warning.accent = MUI_RGB(185, 28, 28);
warning.radius = 8;
mui_obj_set_style(stop_button, &warning);
```

The object keeps the pointer, so the style must stay valid. A style can also have a border, a vertical gradient, and a soft shadow. The button and the panel
draw all of these. The other widgets use the colors and the radius.

### States

A widget shows its state without your help. It changes to `accent_hover` when it is hovered, focused, or pressed, and to `disabled` when you disable it. The
widget that has the focus gets an outline, so a product with keys or an encoder is usable without touch. For a touch-only product, turn the outline off with
`MUI_CFG_FOCUS_OUTLINE=0`.

## Animate

To move, resize, or fade an object, name the property, the target value, the time, and the curve:

```c
mui_obj_animate(panel, MUI_PROP_X, 120, 300, MUI_EASE_OUT);     /* to x = 120 in 300 ms */
mui_obj_animate(panel, MUI_PROP_OPACITY, 0, 200, MUI_EASE_LINEAR);
```

`mui_tick()` runs the animations, and eight can run at once by default. To animate a value of your own, fill in an `mui_anim_t` with a function that
receives the value. When you delete an object, its animations stop.

> **Tip:** Animate small objects. Each step redraws the area where the object was and the area where it is now, and
> [that area decides the time](05-rendering.md#worked-example-how-long-one-screen-takes).

## Leave out what you don't use

Each feature has a define in `mui_config.h`. Set it to 0 to remove the code and the memory of the feature. The following table groups them. All of them are
on by default, except video output.

| Area | Features | Defines |
| --- | --- | --- |
| Shapes and styles | Anti-aliasing, borders, gradients, shadows, opacity, styles for each object, button depth, focus outline, panels that draw nothing | `MUI_CFG_AA`, `MUI_CFG_BORDER`, `MUI_CFG_GRADIENT`, `MUI_CFG_SHADOW`, `MUI_CFG_OPACITY`, `MUI_CFG_OBJ_STYLE`, `MUI_CFG_BUTTON_DEPTH`, `MUI_CFG_FOCUS_OUTLINE`, `MUI_CFG_PANEL_NONE` |
| Animation | The animator, extra curves, color fades, flick scrolling, the bounce at its ends | `MUI_CFG_ANIM`, `MUI_CFG_EASING_EXTRA`, `MUI_CFG_STATE_ANIM`, `MUI_CFG_KINETIC`, `MUI_CFG_BOUNCE` |
| Layout | Flex container, wrapping, automatic size | `MUI_USE_FLEX`, `MUI_CFG_FLEX_WRAP`, `MUI_CFG_FLEX_AUTOSIZE` |
| Text | Letter and line spacing, kerning, font cache | `MUI_CFG_TEXT_SPACING`, `MUI_CFG_FONT_KERNING`, `MUI_CFG_FONT_CACHE` |
| Images | 32-bit, palette, transparent, and compressed images, whole-number scaling, nine-slice, drawing from the display's work buffer | `MUI_CFG_IMG_ARGB`, `MUI_CFG_IMG_PALETTE`, `MUI_CFG_IMG_ALPHA`, `MUI_CFG_IMG_RLE`, `MUI_CFG_IMG_SCALE`, `MUI_CFG_IMG_NINE`, `MUI_CFG_IMG_WORK` |
| Input | Long press, swipe, pinch, touches that pass labels and images, clicks that reach the parents, the look of a button when the finger leaves it | `MUI_CFG_LONG_PRESS`, `MUI_CFG_SWIPE`, `MUI_CFG_MULTITOUCH`, `MUI_CFG_TOUCH_THROUGH`, `MUI_CFG_CLICK_UP`, `MUI_CFG_SLIDE_OFF` |
| Video output | Whole lines on request, for VGA, DVI, and RGB panels | `MUI_CFG_SCAN` |
| Widgets | Each widget | `MUI_USE_BUTTON`, `MUI_USE_SLIDER`, and so on |

Set a define on the command line of the compiler, such as `-DMUI_CFG_SHADOW=0`, or put all of them in a header and name it in `MUI_CONFIG_FILE`. The linker also drops a
widget that your program never creates, if you build with `--gc-sections`.

### Sizes

The following table shows what the switches do to the size of the whole core library, with every widget linked in.

| Build | Flash | Static RAM |
| --- | ---: | ---: |
| Every feature on | 52,272 bytes | 1,148 bytes |
| Optional features off, and `MUI_CFG_IMG_WORK=0` | 28,780 bytes | 685 bytes |

The numbers are for a Cortex-M0 in RGB565, compiled with clang 22 and `-Os` at commit `6295bd8`, and the lean row at `55d95bf`. They don't include the band buffers or the objects, which the library
allocates when it runs. To measure again, see [Measure the size](12-build-test-extend.md#measure-the-size).

## What to remember

- Use fixed positions for fixed screens, a flex container for rows and lists, and a grid for forms.
- Set the font before you create widgets.
- A style applies to an object and everything inside it.
- A feature that you turn off costs nothing.

Next, [Runtime screens](07-runtime-screens.md) moves the screen out of the firmware.
