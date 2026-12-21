# The core

The core keeps a tree of objects, turns input into events, and remembers what changed. This chapter explains those ideas and the rules that
come with them. The rules are few, and most surprises in a user interface come from breaking one.

> **In this chapter:** You learn the following:
>
> - How objects form a tree, and what a parent does for its children.
> - How a touch or a key finds the widget that handles it.
> - Why you can delete an object from its own callback.
> - Where memory comes from, and what happens when it runs out.
> - Which functions an interrupt can call.

## Objects and the tree

Everything on the display is an *object*. A *widget* is a kind of object, such as a button or a slider. Each object has one parent, and the root of
the tree is the *screen*, which `mui_screen()` returns. The following figure shows a small tree.

![The screen has a label, a panel, and a button. The panel has a slider and another label.](figures/04-tree.svg "A tree of objects")

A parent does five things for its children:

- **Position.** A child's position is relative to its parent. When you move a panel, its contents move with it.
- **Clipping.** A child never draws outside its parent.
- **Order.** The parent draws first. Among children, the one that you created last is on top.
- **Style and opacity.** A child uses the nearest style that a parent set, and it fades with its parent.
- **Lifetime.** When you delete a parent, its children go too.

You create a widget with a function that takes the parent, and you keep the pointer that it returns:

```c
mui_obj_t *card = mui_panel_create(mui_screen());
mui_obj_set_pos(card, 10, 10);
mui_obj_set_size(card, 200, 100);

mui_obj_t *ok = mui_button_create(card, "OK");  /* inside the panel */
mui_obj_set_pos(ok, 8, 60);                     /* at (18, 70) on the display */
```

### What an object costs

On a Cortex-M0 with every feature on, the part that all objects share is 48 bytes. Without styles for each object, opacity, and color
fades, it is 40 bytes. Each widget adds its own fields, such as the value of a slider, and the copy of its text.

## Retained drawing

You don't draw. You describe what is on the screen once, and change it later. The library keeps the description and draws from it
whenever it needs to. This design is called a *retained* user interface.

Each setter compares or stores the new value, and marks the object's rectangle as changed. The next refresh draws the changed areas. If
you set ten values between two refreshes, the library draws the result once.

> **Key idea:** A setter is cheap, because it stores a value and marks an area. The cost comes later, and it depends on the size of the
> area.

## Events

An object reports what happened through one callback. The following table lists the events.

| Event | When it happens |
| --- | --- |
| `MUI_EV_CLICKED` | The user tapped a button or a row of a list, or chose a button in a dialog. |
| `MUI_EV_CHANGED` | The user changed a value, a state, a selection, or a text. |
| `MUI_EV_SUBMIT` | The user pressed Enter in a text field. |
| `MUI_EV_LONG_PRESS` | A press stayed in place. |
| `MUI_EV_SWIPE` | A quick drag ended. |
| `MUI_EV_PINCH`, `MUI_EV_PINCH_END` | Two fingers moved, or one of them lifted. |

You install the callback with a pointer of your own, which the library passes back:

```c
static void on_ok(mui_obj_t *button, mui_event_t event, void *user)
{
    if (event == MUI_EV_CLICKED) save((settings_t *)user);
}

mui_obj_set_callback(ok, on_ok, &settings);
```

A click also goes up the tree: each parent that has a callback receives it after the object itself. A callback on a panel can therefore handle every
button inside it. `mui_event_source()` tells you which object the user clicked, and `mui_event_stop()` keeps the click from the parents above. The other
events stay with their object.

A setter doesn't send an event. When your code calls `mui_slider_set()`, the slider moves, and its callback stays silent. This way, two widgets can
update each other without a loop.

## How input finds its object

You report input in raw form, and the library decides who gets it.

**A press** goes to the object under the finger: the deepest one in the tree, and the top one if several overlap. An object that only shows something,
such as a label or an image, doesn't keep a press from a button that it covers. To change this for one object, call `mui_obj_set_touch()`. If the object doesn't
handle a press, its parent gets a chance, and so on up to the screen. For this reason, a drag that starts on a label can still scroll the view around it.

**A drag** stays with the object that took the press, even when the finger leaves it. A scroll view is the exception. It can take over a drag that
started on a button inside it, and then the button isn't clicked.

**A release** goes to the object that took the press. A button counts it as a click only if the finger is still over it, and it stops looking pressed while
the finger is elsewhere. If nothing takes the press, a tap is a click on the object under the finger. A tap on a label in a panel therefore reaches the
panel's callback.

**A key** goes to the object that has the focus. If no object handles it, the arrow keys and `MUI_KEY_NEXT` and `MUI_KEY_PREV` move the
focus. Report a rotary encoder with `mui_input_encoder()`, and it moves the focus too. A click of the encoder on a slider switches to
adjusting the value, and the outline becomes double.

**A popup**, such as a dialog or an open combo box, receives input before everything else. A press outside it closes it.

**Gestures** climb the tree in a different way: a long press, a swipe, or a pinch goes to the nearest object, from the finger up, that has a
callback. A panel with a callback can therefore receive swipes that start on the labels inside it.

## Delete objects

You can delete any object from any callback, including the object that the callback belongs to:

```c
static void on_close(mui_obj_t *button, mui_event_t event, void *user)
{
    (void)button;
    if (event == MUI_EV_CLICKED) mui_obj_delete((mui_obj_t *)user); /* the card that holds the button */
}
```

This is safe because deleting has two stages. The library first marks the object and its children as deleted, which hides them and removes
them from the focus, the press, and the animations. It frees the memory when the outermost event handler has returned, so the widget code that is
still running never reads freed memory.

After you delete an object, don't use its pointer. If a pointer can come from outside your code, check it with `mui_obj_valid()`. It walks
the tree to look for the pointer and never reads through it, so a stale value is safe to pass.

## Type checks

Every widget function checks its object. If you pass a button to `mui_slider_set()`, or `NULL`, nothing happens. A getter returns a
default, such as 0 or an empty string. A mistake like that shows up as a widget that doesn't react, not as a crash.

To check a type yourself, call the function for that widget, such as `mui_is_slider()`.

## Memory

The core tells your allocator what each allocation is for, so one allocator can take each kind from a different place. The kinds are
`MUI_MEM_SCREEN` (widgets and their data), `MUI_MEM_IMAGE` (image rows while they draw), `MUI_MEM_DISPLAY` (the band buffers), and
`MUI_MEM_STORAGE` (the storage buffer). A buffer that you give never reaches the allocator: the band buffers in
`mui_display_t.bands`, the storage buffer in `mui_storage_init(drv, buf, size)`, and the image rows in `mui_display_t.work`.

**With the runtime**, five features each take their memory one of two ways, chosen when you build: `MUI_RT_MEM_STATIC`, a block that
the runtime declares, or `MUI_RT_MEM_ALLOC`, your allocator from `mui_rt_set_heap()`. The features are the screen, image rows, the
display bands, the storage buffer, and the script block. `MUI_RT_MEM_PROFILE` sets all five at once:

| Profile | Screen and image rows | Display, storage, and script | Choose it when |
| --- | --- | --- | --- |
| `MUI_RT_MEM_STANDARD`, the default | Allocated | Static | Your board has a heap. |
| `MUI_RT_MEM_CONSTRAINED` | Static | Static | Your board has no heap, or you want every byte placed when you build. |
| `MUI_RT_MEM_DYNAMIC` | Allocated | Allocated | A large board, or a PC, that sizes everything as it runs. |

Call `mui_rt_mem_setup(&display)` before `mui_init()`, and `mui_rt_storage_init()` in place of `mui_storage_init()`. If a feature
allocates and you gave no allocator, `mui_rt_mem_setup()` fails and reports `MUI_ERR_NO_HEAP`. In every profile, a page that runs out
fails to load with `MUI_RT_E_MEMORY` and gives back what it took. After your largest page loads, `mui_rt_mem_peak()` gives the most
that the screen held. For each feature's macro and default size, see [Memory](../RUNTIME.md#memory).

**Without the runtime**, give your own allocator with `mui_set_allocator()`. By default the core links no `malloc()`
(`MUI_CFG_STDLIB_ALLOC=0`), so a firmware that gives nothing, and supplies no buffers, has no memory, and `mui_init()` fails. Build with
`MUI_CFG_STDLIB_ALLOC=1` to use `malloc()` and `free()`. The PC builds of this repository, the simulator and the tests, set it to 1:
the CMake option `MUI_STDLIB_ALLOC` is on unless you cross-compile. With the runtime, the same switch means that a feature set to
allocate uses `malloc()` when you give no allocator.

The following table shows what each profile costs in the scripted test firmware on a Cortex-M0+ with GCC 13.3 and `-Os`, as the
runtime measured it. The RAM leaves out the blocks themselves: in `CONSTRAINED`, the screen 4,096 bytes, image rows 640, display
4,096, and script 1,024.

| Profile | Flash | Static RAM |
| --- | ---: | ---: |
| `CONSTRAINED` | 42,432 bytes | 2,248 bytes |
| `STANDARD`, with your functions | 42,500 bytes | 2,268 bytes |
| `DYNAMIC`, with your functions | 42,488 bytes | 2,268 bytes |
| `STANDARD`, with `malloc()` | 43,122 bytes | 2,676 bytes |

`malloc()` costs about 620 bytes of flash and 410 bytes of RAM more, for the C library's allocator and its tables. For when to choose
each, see [Memory](../RUNTIME.md#memory) and [Memory from buffers or an allocator](../RUNTIME_SIZE_BREAKDOWN.md#memory-from-buffers-or-an-allocator).

The library allocates memory at these times:

- **At the start.** `mui_init()` allocates the band buffers, and `mui_storage_init()` allocates the streaming buffer.
- **When you create a widget**, and when you set a text that the widget copies.
- **While it draws** some images: a compressed image, a scaled image, or a palette in external storage needs a short-lived buffer.
  Give `mui_display_t` a `work` buffer and `work_size`, and these come from it, so your allocator doesn't depend on your images.
  Images draw one at a time, so the buffer needs what the largest image takes in one draw. Each piece rounds up to 8 bytes, and the
  start of the buffer can lose up to 7 bytes to alignment:
  - A palette image (P1 to P8) in external storage: 4 bytes for each color, on every draw.
  - A compressed image: one decoded row of its full width `w`, in its own format: `MUI_STRIDE(w)` for the display format, `w × 4` for
    ARGB, `MUI_STRIDE(w) + w` for the display format with alpha, and `w` times its bits for each pixel, divided by 8 and rounded up,
    for a palette or a mask.
  - A scaled image, by a factor `n`: one row of `(w + 2) × n` pixels in its own format, at most. With alpha, add one byte for each of
    those pixels.

  If it's too small, the image is skipped and `MUI_ERR_NO_MEMORY` is reported. Studio computes the size for a project: see
  [Set what your board supports](https://github.com/TannerHollis/mUI-Studio/blob/main/docs/HOW_STUDIO_WORKS.md#set-what-your-board-supports).

Any of these can fail, so the rules for a failure are part of the design:

- A constructor returns `NULL` and leaves nothing behind.
- A setter keeps the old value.
- A drawing operation skips the image for that refresh.
- In each case, the library reports `MUI_ERR_NO_MEMORY` to your error handler.

A test builds a screen with every widget and makes each allocation fail in turn, so these rules hold for every widget.

> **Important:** Some widgets keep a pointer to your text instead of a copy: the text of a checkbox, a radio button, and a tooltip, and the items of a
> list box, a combo box, and a roller. Those strings must live as long as the widget. The comments in `mui.h` say which functions keep a pointer.

## One caller

The library has one global instance, and it isn't reentrant. Call every function from one place, which the documentation calls the *main
context*: your main loop, or one task of a real-time operating system. Callbacks run there too.

An interrupt can call four functions, and no others:

- `mui_display_flush_done()` and `mui_display_flush_failed()`
- `mui_storage_read_done()` and `mui_storage_read_failed()`

If a touch controller raises an interrupt, store the reading in a variable, and report it from the main loop.

## Time

The library has no timer of its own. Call `mui_tick()` once for each pass of the main loop with the milliseconds since the last call. It runs the
animations, the long press, the cursor of a text field, the delay of a tooltip, and flick scrolling.

If you never call it, the library still works, without those effects.

## The C++ wrapper

The header `mui.hpp` wraps the same functions in classes. It has no source file, and it uses no heap, exceptions, or standard containers:

```cpp
mui::Button ok(mui::screen(), "OK");
auto on_ok = [](mui::Obj, mui_event_t) { /* ... */ };
ok.on(on_ok);                               // on_ok must outlive the button.
```

A wrapper object is a handle, like a pointer. When it goes out of scope, the widget stays. To delete the widget, call `remove()`.

## What to remember

- Objects form a tree, and a parent positions, clips, styles, and deletes its children.
- Setters store and mark. They don't draw, and they don't send events.
- You can delete any object from any callback.
- Call the library from one place. Only the four functions that report the end of a transfer are safe in an interrupt.

Next, [Rendering](05-rendering.md) follows a changed area to the display.
