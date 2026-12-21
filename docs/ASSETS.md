# Asset formats

This page describes the asset files that `mui_bake` (`tools/mui_bake.c`) writes and that the
library reads. Use it if you write your own tool or check assets by hand.

All numbers are little-endian.

## Common prefix

Every asset starts with a 12-byte prefix.

| Offset | Size | Field | Notes |
|---|---|---|---|
| 0 | 1 | Magic | The letter `M`. |
| 1 | 1 | Kind | `I` for an image, `F` for a font. |
| 2 | 1 | Version | `1`. |
| 3 | 1 | Flags | Bit 0 is set when RGB565 pixels are byte-swapped. |
| 4 | 4 | Size | The total size of the asset, including the prefix. |
| 8 | 4 | CRC-32 | Covers the bytes from offset 12 to the end. |

The library rejects a native-format asset whose pixel format or byte order
doesn't match the build. Call `mui_asset_verify()` to check the size and the CRC
of an asset. It reads the whole asset, so call it at start-up, not each frame.

## Images

The image header is 28 bytes, followed by the palette, if any, and the payload.

| Offset | Size | Field |
|---|---|---|
| 12 | 1 | Type. See the table below. |
| 13 | 1 | Native pixel format, for the native types. |
| 14 | 2 | Width. |
| 16 | 2 | Height. |
| 18 | 1 | Flags. Bit 0 is RLE, and bit 1 means a transparent index. |
| 19 | 1 | Palette entry count minus one. |
| 20 | 1 | Transparent palette index. |
| 24 | 4 | Payload size in bytes. |

| Type | Value | Contents |
|---|---|---|
| `MUI_IMG_NATIVE` | 0 | Pixels in the pixel format of the build. |
| `MUI_IMG_A1`, `A2`, `A4`, `A8` | 1, 2, 4, 8 | A coverage mask that you tint when you draw it. |
| `MUI_IMG_ARGB` | 32 | 32-bit ARGB pixels. |
| `MUI_IMG_NATIVE_A` | 33 | For each row, the native pixels, and then one alpha byte for each pixel. |
| `MUI_IMG_P1`, `P2`, `P4`, `P8` | 0x41, 0x42, 0x44, 0x48 | Palette indexes. The palette has 4-byte `0x00RRGGBB` entries. |

Rows are padded to whole bytes. Compressed payloads use a PackBits-style
scheme over the whole payload. A control byte below 128 is followed by
`control + 1` literal bytes. A control byte of 128 or more is followed by one
byte that repeats `control - 125` times.

## Fonts

The font header is 28 bytes, and then come the ranges, the glyph table, the
kerning table, and the glyph bitmaps.

| Offset | Size | Field |
|---|---|---|
| 12 | 1 | Bits per pixel. |
| 13 | 1 | Flags. Bit 0 means the font has kerning. |
| 14 | 2 | Line height. |
| 16 | 2 | Ascent. |
| 18 | 1 | Number of ranges. |
| 20 | 2 | Total number of glyphs. |
| 22 | 2 | Number of kerning pairs. |
| 24 | 4 | Offset of the kerning table. |

A range is 8 bytes: the first code point (4 bytes), the count (2 bytes), and
the index of its first glyph (2 bytes). A glyph entry is 12 bytes: the bitmap
offset (4 bytes), width, height, x offset, y offset, advance, and 3 bytes of
padding. A kerning entry is 6 bytes: the left glyph index (2 bytes), the right
glyph index (2 bytes), a signed adjustment in pixels, and 1 byte of padding.
Kerning entries are sorted by left and then right index.

## Pack assets for external flash

`mui_bake pack` joins baked `.bin` files into one image for external flash and
writes a header with the address and the size of each asset.

```
mui_bake pack <manifest.txt> <out.bin> <out.h> [--align <n>] [--base <addr>]
```

The manifest is a text file with one asset on each line: a name, white space,
and the path of a `.bin` file that `mui_bake font` or `mui_bake image` wrote.

```
# name     path
font_body  build/font_body.bin
logo       "C:/Users/John Smith/project/logo.bin"   # a path with a space
```

- A name can hold only letters, digits, and underscores. The header names the
  asset in upper case: `MUI_ASSET_LOGO_ADDR` and `MUI_ASSET_LOGO_SIZE`.
- Put a path that has a space in double quotes. A path without a space works
  with or without quotes. A quoted path can't hold a double quote.
- A relative path is relative to the folder that you run `mui_bake` in.
- A `#` outside quotes starts a comment. Blank lines are ignored.
- A line can hold up to 2,046 characters.

If a line is malformed, `mui_bake` stops and names the manifest, the line
number, and the problem. For example, an unquoted path with a space gives
`assets.txt line 3: unexpected text after the path; put a path that has a
space in double quotes`.

`--align` sets the alignment of each asset in bytes. The default is 4.
`--base` sets the address of the first byte of the image in flash. The default
is 0. The header also defines `MUI_ASSETS_TOTAL_SIZE`.

## Choose features

Each decoder has a switch. Turn off the ones that you don't use:
`MUI_USE_IMG_FORMATS` for 32-bit, palette, and transparent images, and
`MUI_USE_IMG_RLE` for compressed ones. `MUI_MAX_FONT_RANGES` sets how many ranges
a font can have. [Choose your features](guide/11-choose-your-features.md) lists every
switch.

## Limits

- A native image with alpha, read from external storage, needs a row of pixels
  and alpha to fit in half of the stream buffer.
- A compressed image decodes one row at a time into a buffer that the library
  gets from `mui_malloc()`.
- A palette in external storage is copied into RAM while the image draws.
- Indexed and alpha images are drawn in software. The accelerator hooks don't
  cover them.

For the terms on this page, see the [glossary](PORTING.md#glossary) in the
porting guide.
