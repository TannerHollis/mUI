# The mUI guide

This folder holds the guide to how mUI works, from the core library to mUI Studio. Start with [About this guide](01-about-this-guide.md), which has
reading paths, or pick a chapter.

| Part | Chapters |
| --- | --- |
| I: Get oriented | [1. About this guide](01-about-this-guide.md)<br>[2. mUI at a glance](02-mui-at-a-glance.md)<br>[3. Guided tour](03-guided-tour.md) |
| II: The core | [4. The core](04-core.md)<br>[5. Rendering](05-rendering.md)<br>[6. Widgets and style](06-widgets-and-style.md) |
| III: The runtime | [7. Runtime documents](07-runtime-documents.md)<br>[8. The script language](08-script-language.md)<br>[9. Screens and bundles](09-screens-and-bundles.md) |
| IV: The tools | [10. The three outputs](10-three-outputs.md)<br>[11. mUI Studio](11-studio.md) |
| V: Your product | [12. Port mUI to your board](12-porting.md)<br>[13. Build, test, and extend](13-build-test-extend.md)<br>[14. Limits](14-limits.md) |
| Appendixes | [A. Script reference](A-script-reference.md)<br>[B. Source map](B-source-map.md)<br>[C. Keyboard and mouse reference](C-shortcuts.md)<br>[D. Glossary](D-glossary.md) |

## Files in this folder

The following table lists what the folder holds.

| Path | What it holds |
| --- | --- |
| `NN-name.md` | One chapter per file |
| `figures/` | Diagrams, as SVG |
| `images/` | Pictures that the library drew |
| `examples/` | Programs that the text explains. The build compiles and runs them as tests. |

The test `doc_links` checks every link in these pages.

## Style

Follow the [Google developer documentation style guide](https://developers.google.com/style). In short:

- Address the reader as *you*. Use the present tense and the active voice.
- Write short sentences with one idea each, and use common words.
- Use sentence case for headings. Start a task heading with a verb, and a concept heading with a noun.
- Put conditions before instructions: "To undo the change, press **Ctrl+Z**."
- Introduce each table, figure, list, and code block with a full sentence.
- Write link text that says where the link goes, and give every figure alternative text.
- Say what mUI does now, and say what nobody has tested.
- Check every snippet against the code. If it is a whole program, put it in `examples/`.
- Explain here, and keep full tables in the reference pages in [`docs`](../PORTING.md).
