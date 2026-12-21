# Guided tour

This tour runs each part of mUI on your PC: the widgets in a simulator, a screen in C, a compiled screen with a script, and the same kind of
screen in Studio. You don't need a board.

> **In this chapter:** You learn the following:
>
> - How to build mUI and start the simulator.
> - What a complete program in C looks like, and what it sends to the display.
> - How a screen file and a script do the same job without C.
> - How to change a screen in Studio and build the files for a device.

## Before you start

You need CMake 3.16 or later, Ninja, and a C and C++ compiler. On Windows, Visual Studio with the C++ workload has all three. On Linux, use GCC or Clang.
[Build the library](13-build-test-extend.md#build-the-library) has the details for each system. Studio also needs Qt 6.5 or later.
If you don't have Qt, do the first three stops and skip the last one.

To build everything except Studio, and to run the tests, run the following commands in the folder of the repository. On Windows, run them in a Developer PowerShell
for Visual Studio:

```sh
cmake -S . -B out/build/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DSDL_SHARED=OFF -DSDL_STATIC=ON
cmake --build out/build/release
ctest --test-dir out/build/release
```

## Stop 1: See the widgets

The simulator shows the library in a window. To start it, run the following command:

```sh
out/build/release/sim/mui_sim
```

![The simulator, with a progress bar, buttons, a checkbox, a toggle, a slider, a text field, radio buttons, a combo box, a list, an image, and a scroll view.](images/03-simulator.png "The simulator")

Drag the slider, choose an item in the list, and type in the text field. The simulator behaves like a small device: it receives bands
through a pretend interrupt, and it reads the image from a pretend external flash. Its source, `sim/main.cpp`, is a model
for your own port.

## Stop 2: A screen in C

The example [`ch03_thermostat.c`](examples/ch03_thermostat.c) is a complete program. It describes a display, makes three
widgets, and reacts to the slider. This part makes the widgets:

```c
mui_obj_t *title = mui_label_create(mui_screen(), "Temperature");
mui_obj_set_pos(title, 12, 10);

mui_obj_t *slider = mui_slider_create(mui_screen(), 15, 30);
mui_obj_set_pos(slider, 12, 50);
mui_obj_set_size(slider, 160, 20);
mui_obj_set_callback(slider, on_slider, NULL);

reading = mui_label_create(mui_screen(), "15");
mui_obj_set_pos(reading, 190, 50);
```

When the user moves the slider, the library calls this function, which updates the label:

```c
static void on_slider(mui_obj_t *slider, mui_event_t event, void *user)
{
    (void)user;
    if (event != MUI_EV_CHANGED) return;
    char text[8];
    snprintf(text, sizeof text, "%d", mui_slider_value(slider));
    mui_label_set_text(reading, text);      /* marks the label's area as changed */
}
```

The display is 240 by 135 pixels, with 16 bits for each pixel, and a band has 15 rows. The program prints each band instead of sending it. It then
taps the middle of the slider and draws again. To run it, use this command:

```sh
out/build/release/tests/guide_ch03_thermostat
```

### Worked example: what one tap costs

The first frame draws the whole screen in 135 / 15 = 9 bands of 7,200 bytes. After the tap, the program prints the following lines:

```text
tap
band 10: x 190, y 50, 20 x 21 pixels, 840 bytes
band 11: x 12, y 50, 160 x 20 pixels, 6400 bytes
set point 23, label "23"
```

The tap changed two areas, the label and the slider, and the library sent those and nothing else. That is 7,240 bytes instead of the
64,800 bytes of the whole screen, or about one ninth.

The slider's area has 20 rows, and a band has 15. It still fits in one band, because the area is narrower than the screen: the buffer holds 7,200
bytes, and a row of 160 pixels needs 320, so 22 rows fit.

> **Try it:** In the example, change `band_lines` to 5, build again, and run the program. The first frame now takes 27 bands, and the
> test at the end of the program reports a failure, because it expects 9.

## Stop 3: A screen at run time

The runtime builds widgets from a compiled screen, and a script in the same screen reacts to them.
The demo compiles its pages, its template, and its scripts into a bundle when it starts, as Studio does when it builds one. To start the demo, run the following command:

```sh
out/build/release/sim/mui_rt_demo
```

![The runtime demo on a dark screen, with a counter at 3, a slider, a progress bar, and two added items.](images/03-runtime-demo.png "The runtime demo after a few clicks")

Click **Count**, drag the slider, and click **Add an item**. Then open `examples/runtime/home.screen` in a text editor. The following lines
connect the slider to the progress bar and make the counter work:

```c
persist int presses;                    // survives a restart

bind bar->value = vol->value;           // the progress bar follows the slider

void on_inc(button *self) {
  char text[12];
  presses += 1;
  format(text, "%d", presses);
  count->text = text;
}
```

**Add an item** calls `template("Item", items)`, which adds a copy of the template in `item.screen`. [The script language](08-script-language.md) explains templates.

> **Try it:** In `home.screen`, change the text of the button from `Count` to `Add one`, save the file, and start the demo again. You
> didn't rebuild the demo: it compiled the changed page when it started.

## Stop 4: A screen in Studio

Studio edits the same kind of screen with the mouse. It's in [a repository of its own](https://github.com/TannerHollis/mUI-Studio), so clone that first. To build it and open the
sample project on Windows, run the following commands in its folder. Linux commands follow.

```powershell
.\build.bat
```

```powershell
out\studio\mui-studio.exe --project examples\thermostat.muiproj
```

On Linux, run these commands instead. The window opens under WSL, but nobody has worked through these steps on Linux yet. [Build Studio](13-build-test-extend.md#build-studio)
lists what you need:

```sh
sh build.sh
```

```sh
out/studio/mui-studio --project examples/thermostat.muiproj
```

![mUI Studio with the toolbox on the left, the thermostat screen on the canvas, and the properties of the Apply button on the right.](images/window-light.png "The thermostat project in Studio")

1. In the **Project Explorer**, double-click the screen **demo**.
2. On the canvas, click the slider. The **Properties** panel shows its values.
3. Change **Maximum** to `35`, and press **Enter**. The knob moves, because the canvas draws with the library.
4. Press **Ctrl+Z** to undo the change.
5. Press **F7** to build the fonts and images. The **Build Output** panel shows what goes into each memory of the device, which [mUI Studio](11-studio.md) explains.

To go further, press **F8** to export the project as C code, or **Shift+F7** to build a bundle. [The two
outputs](10-two-outputs.md) explains the difference.

## What to remember

- The simulator, the example, the demo, and the canvas of Studio all draw with the same library.
- After a change, the library sends only the areas that changed.
- A screen file and a script can replace the C code of a screen.

Next, [The core](04-core.md) explains objects, events, and memory.
