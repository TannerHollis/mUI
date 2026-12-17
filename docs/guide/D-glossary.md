# Glossary

This appendix explains the terms of the guide. The last column names the chapter that covers the term.

## The core

The following terms are about objects, drawing, and input.

| Term | Meaning | Chapter |
| --- | --- | --- |
| Accelerator hook | A function of yours that lets 2D hardware do a fill, a copy, or a blend | [5](05-rendering.md) |
| Anti-aliasing | Softening an edge by blending the shape with what is behind it | [5](05-rendering.md) |
| Asset | A font or an image that `mui_bake` converted | [5](05-rendering.md) |
| Band | A strip of rows that the library draws into a buffer and sends to the display | [5](05-rendering.md) |
| Callback | Your function that receives the events of an object | [4](04-core.md) |
| Canvas | In C, the buffer and the clipping that a draw function gets. In Studio, the area where you edit a screen | [13](13-build-test-extend.md) |
| Changed area | A rectangle that the next refresh draws again | [5](05-rendering.md) |
| DMA | Hardware that moves data while the CPU does something else | [5](05-rendering.md) |
| Flex container | A widget that arranges its children in a row or a column | [6](06-widgets-and-style.md) |
| Flush | The function of yours that starts sending a band | [12](12-porting.md) |
| Focus | The object that receives keys | [4](04-core.md) |
| Framebuffer | Memory for one full picture of the display | [5](05-rendering.md) |
| Glyph | The picture of one character in a font | [5](05-rendering.md) |
| Main context | The one place that calls the library, such as your main loop | [4](04-core.md) |
| Nine-slice | An image with fixed corners that fills a box of any size | [6](06-widgets-and-style.md) |
| Object | A node in the tree that the library draws | [4](04-core.md) |
| Pixel format | How many bits a pixel has, and what they mean | [5](05-rendering.md) |
| Popup | An object that draws above everything and receives input first | [4](04-core.md) |
| Refresh | Drawing the changed areas and sending them | [5](05-rendering.md) |
| Retained | Said of a library that keeps the description of the screen and draws from it | [4](04-core.md) |
| Screen | The root object. In Studio and the runtime, also one document | [4](04-core.md) |
| Style | The colors, the font, and the shape options that widgets draw with | [6](06-widgets-and-style.md) |
| Widget | A kind of object, such as a button | [6](06-widgets-and-style.md) |

## The runtime and Studio

The following terms are about documents, scripts, and projects.

| Term | Meaning | Chapter |
| --- | --- | --- |
| Binding | A rule that keeps a property equal to an expression | [8](08-script-language.md) |
| Board function | A function in C that a typed script can call | [8](08-script-language.md) |
| Bundle | The screens, scripts, fonts, and images of a project, found by name | [9](09-screens-and-bundles.md) |
| Bytecode | The compact form of a typed script that the device runs | [8](08-script-language.md) |
| Compiled screen | A screen as records that the runtime turns into widgets, with no parser on the device | [9](09-screens-and-bundles.md) |
| Document | A screen as XML, as the runtime loads it | [7](07-runtime-documents.md) |
| Element | One item in a document, such as `<button>`. The runtime makes an object from it | [7](07-runtime-documents.md) |
| Handler | A function that an attribute such as `onclick` names | [7](07-runtime-documents.md) |
| Packed document | A compressed document | [9](09-screens-and-bundles.md) |
| Project | The file that describes the display, the memories, the screens, and the resources | [11](11-studio.md) |
| Resolver | Your function that turns the name of a font or an image into the asset | [7](07-runtime-documents.md) |
| Static export | C code that Studio writes for the screens | [10](10-three-outputs.md) |
| Tag | The name of an element, such as `button` | [7](07-runtime-documents.md) |
| Virtual machine (VM) | The part of the runtime that runs bytecode | [8](08-script-language.md) |
