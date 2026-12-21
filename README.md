<div align="center">

# mUI

**Draw the screen. Write what it does. Run it in a few kilobytes of RAM.**

A user interface library for microcontrollers in C, with screens that load at run time. A desktop editor, mUI Studio, is available separately.

**[Read the guide](https://tannerhollis.github.io/mUI/)** &nbsp;·&nbsp; [PDF](docs/guide/mUI-Guide.pdf)

</div>

## No memory for a full picture? Draw in strips

A 320 by 240 color display needs 150 KB for one picture. mUI draws the screen in strips of a few rows, so a buffer of 5 KB is enough. It redraws only what changed, and your DMA sends each strip while the CPU goes on.

The core is C99 with integer math only, for parts as small as a Cortex-M0. It supports six pixel formats, from 1 to 32 bits.

## Twenty-six widgets, in your colors

<table>
  <tr>
    <td width="50%" valign="top">
      <img src="docs/guide/images/06-widgets.png" alt="Buttons, sliders, lists, tabs, a dial, and a chart on a light and on a dark background.">
      <br><b>Light and dark</b><br>
      From labels and buttons to charts, dialogs, and a keyboard.
    </td>
    <td width="50%" valign="top">
      <img src="docs/guide/images/06-mui-styles.png" alt="The same widgets in cream and dark blue-gray, with blue and magenta accents.">
      <br><b>Styles and themes</b><br>
      Use a preset, or give any widget its own colors, corners, border, and shadow.
    </td>
  </tr>
</table>

Every widget and effect has a switch, and a tool can set the switches from your screens. What you turn off costs no flash and no RAM. [Choose your features](https://tannerhollis.github.io/mUI/choose-your-features.html) lists them all, with their sizes.

## A few lines of C

Make a button, and say what happens when the user taps it:

```c
mui_begin(&config);                         /* Your display, font, and memory. */

mui_obj_t *ok = mui_button_create(mui_screen(), "OK");
mui_obj_set_callback(ok, on_ok, NULL);

for (;;) {
    mui_tick(elapsed_ms());
    mui_refresh_step();                     /* Draws one strip, and returns. */
}
```

If you prefer C++, a header-only wrapper has the same widgets as classes.

## Or no C at all

Draw the screen in mUI Studio, and add a script. The canvas draws with the real library, so you see what the device draws. Then choose how the screen gets to the device:

- **As C code.** It compiles into your firmware, and the device needs no screen loader.
- **As one bundle.** Compiled screens, scripts, fonts, and images sit together in flash, and the device finds each one by name, so you can change a screen without a new firmware.

[The two outputs](https://tannerhollis.github.io/mUI/two-outputs.html) compares them.

## Get started

You need CMake 3.16 or later, Ninja, and a C and C++ compiler. On Windows, Visual Studio with the C++ workload has all three. On Linux, use GCC or Clang. In the folder of the repository, run the following commands. On Windows, run them in a Developer PowerShell for Visual Studio:

```sh
cmake -S . -B out/build/release -G Ninja -DCMAKE_BUILD_TYPE=Release -DSDL_SHARED=OFF -DSDL_STATIC=ON
cmake --build out/build/release
ctest --test-dir out/build/release
```

```sh
out/build/release/sim/mui_sim
```

The first three commands build everything and run the tests. The last one shows the widgets in a window. The build is tested on Windows and Linux, and nobody has tried it on macOS yet. [Build the library](https://tannerhollis.github.io/mUI/build-test-extend.html#build-the-library) has the details for each system. Then follow the [guided tour](https://tannerhollis.github.io/mUI/guided-tour.html).

On a board, you give the library its memory once, when you start it: fixed buffers, or your own `alloc` and `free`. It never calls `malloc()` by itself. [Memory](https://tannerhollis.github.io/mUI/memory.html) shows how.

mUI Studio, the editor, is in [its own repository](https://github.com/TannerHollis/mUI-Studio), and needs Qt 6.5 or later. It builds and passes its tests on Windows and Linux, and its window opens on Linux under WSL. Nobody has tried it on a native Linux desktop yet. See [Build Studio](https://tannerhollis.github.io/mUI/build-test-extend.html#build-studio).

## Learn more

| If you want to | Read |
| --- | --- |
| Understand how mUI works, from a touch to the pixels | [The guide](https://tannerhollis.github.io/mUI/), or its [PDF](docs/guide/mUI-Guide.pdf) |
| Bring mUI up on your board | [Port mUI to your board](https://tannerhollis.github.io/mUI/porting.html), and the [porting guide](docs/PORTING.md) |
| Choose what is in your firmware, and see what it costs | [Choose your features](https://tannerhollis.github.io/mUI/choose-your-features.html), and [Memory](https://tannerhollis.github.io/mUI/memory.html) |
| Write screen files and scripts by hand | [Runtime](docs/RUNTIME.md), [tags](docs/RUNTIME_TAGS.md), and [script examples](docs/RUNTIME_EXAMPLES.md) |
| Use the editor | [Studio user guide](https://github.com/TannerHollis/mUI-Studio/blob/main/docs/GUIDE.md) |
| Build, test, or extend mUI | [Build, test, and extend](https://tannerhollis.github.io/mUI/build-test-extend.html) |
| Find your way in the code | [Source map](https://tannerhollis.github.io/mUI/source-map.html) |

> [!IMPORTANT]
> mUI has never run on a physical board. Its tests run on a PC, and for the Cortex-M0 and the Cortex-M0+ the code is only compiled and measured. Before you put it in a product, read [Limits](https://tannerhollis.github.io/mUI/limits.html) and test it on your hardware.

## License

The library, the runtime, their tools, the examples, and the docs are under the [Apache License 2.0](LICENSE), so you can use them in
a closed product. Copyright 2026 TannerHollis. The code that the tools
write into your project is under Apache-2.0 too. A baked font or image keeps the license of the file that it came from. The following parts keep their own licenses:

| Part | License | In your firmware |
| --- | --- | --- |
| [Fonts](resources/fonts/README.md) in `resources/fonts` | Ubuntu Font Licence 1.0, and SIL OFL 1.1 | Only if you bake them |
| `third_party/SDL` | zlib | No, only in the simulator |
| `third_party/lodepng` | zlib | No, only in `mui_bake` |
| `third_party/libschrift` | [ISC](third_party/libschrift/LICENSE) | No, only in `mui_bake` |

[mUI Studio](https://github.com/TannerHollis/mUI-Studio), the editor, is a separate program under GPL-3.0. The code that it exports is
under Apache-2.0.

Versions of this repository from before the change to Apache-2.0 were published under GPL-3.0, and stay under it.
