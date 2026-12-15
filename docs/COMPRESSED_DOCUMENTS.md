# Compressed documents

**Status: built.** `mg_rt_load_packed()` reads this format, and
`rt/tools/mg_rt_pack.c` writes it.

A compressed document is a runtime document, XML and script text included, that
a tool has packed to take less space in internal or external memory. The goal
is space. The format doesn't hide the content.

## What the measurements say

The numbers come from the documents in `examples/runtime` and
`studio/tests/export`, which are 0.7 to 1.5 KB each, 5.6 KB in all. They are
the size of the compressed output divided by the size of the original, so a
lower number is better. The decoder sizes are for Cortex-M0+, built with
`arm-none-eabi-gcc` 13.3 and `-Os`.

| Method | Ratio, each document | Ratio, all six as one | Bare decoder flash | RAM while it runs |
|---|---|---|---|---|
| LZSS, 1 KB window | 0.58 to 0.70, 0.64 in all | 0.48 | 276 B | 1 KB window |
| LZSS, 512 B window | 0.61 to 0.71, 0.66 in all | not measured | 276 B | 512 B window |
| LZ4 block | 0.63 to 0.75, 0.69 in all | 0.45 | 182 B | the whole output |
| Deflate (a reference, not proposed) | 0.50 in all | not measured | not measured | not measured |

A pre-loaded dictionary of the XML words (1,088 B, built from the names in
`mg_rt_schema.c`) lowers LZSS with a 4 KB window from 0.64 to 0.47 on single
documents. The dictionary lives in flash, so it costs 1,088 B and pays back only
above about 6 KB of documents. With a 1 KB window and one large document it
gains only 5%. The format leaves the dictionary out.

A larger document compresses better, because it repeats more. The six
documents together compress to 0.48, against 0.64 one by one.

## The choice

Use **LZSS with a window of up to 1 KB**.

- Its decoder is a loop that fits in about 280 B, and it works on a stream. The
  decoder needs only the window, so a document in external memory never has to
  sit in RAM whole.
- LZ4 is 94 B smaller and, with a long window, compresses a little better. But
  to decode a stream it must remember 64 KB of its own output, or the decoder
  must write the whole document into RAM.
- The window is temporary. The decoder takes it from the heap, `mg_malloc()`,
  and gives it back when the load ends. The static RAM of a firmware doesn't
  grow.

## The net effect

The loader, with its decoder, checksum, header checks, and the glue that feeds
the parser, is **1,016 B of flash** on Cortex-M0+ (`arm-none-eabi-gcc` 13.3,
`-Os`, measured on commit `a92b603` and the change that lets `on` run anywhere). The size check `size_ts_packed_m0` links
`mg_rt_load_packed()` into the test firmware and measures it again on every
run. The figure is the difference from `size_ts_m0`: 46,010 B against 44,994 B.
A firmware that never calls `mg_rt_load_packed()` doesn't link it. The
saving is 35% of the documents at the size of the examples, and up to 52% for a
large document.

| Documents in the firmware | Saved | Net of the 1,016 B loader |
|---|---|---|
| 2.9 KB | 1.0 KB | 0 B, the break-even point |
| 5.6 KB, the repo's examples | 2.0 KB | 0.9 KB |
| 20 KB | 7.2 to 10 KB | 6.2 to 9.4 KB |

The reference encoder packs the six example documents, 5,568 B in all, into
3,609 B with a 1 KB window, which is 0.65. If a firmware keeps its documents in
external memory, the saving is in that memory, and the loader is the only cost
in internal flash.

## How the runtime reads it

```c
mg_rt_doc_t *mg_rt_load_packed(mg_obj_t *parent, const mg_asset_t *asset,
                               uint32_t size, mg_rt_error_t *error);
```

The function takes an asset, the same type that the library uses for fonts and
images, so the packed document can be in internal flash (`MG_ASSET_MEM`) or in
external storage (`MG_ASSET_EXT`). For external storage the function reads
through the `mg_storage_t` driver that you gave to `mg_storage_init()`, and it
waits for each read, so call it from the main loop. `size` is the size of the
packed data, header included.

The function reads 32 bytes at a time, decodes them, and calls `mg_rt_feed()`
with each piece, so the whole document is never in RAM. The widgets appear as
their elements arrive, as they do for any streamed document.

- **RAM.** The decoder takes a window of `2^window` bytes, which is 1 KB at the
  default, from the heap, `mg_malloc()`, and gives it back before the function
  returns. It also takes a few dozen bytes for its state. A stored document
  needs no window.
- **A wrong magic.** A document that doesn't start with the magic below loads as
  plain XML, so both kinds can live side by side.
- **Damaged data.** If the header, the body, or the checksum is wrong, the
  function throws the partial document away, returns NULL, and sets
  `error->status` to `MG_RT_E_READ`. A document that is packed correctly, but
  isn't valid XML, gives the XML error as usual.
- **The script text** still collects in the buffer that the runtime has always
  used, so the RAM at load time is the same as for a plain document, plus the
  window.

The feature has these switches in `mg_rt.h`:

| Switch | Default | Meaning |
|---|---|---|
| `MG_RT_PACKED` | 1 | Set it to 0 to leave out `mg_rt_load_packed()`. The lean size check sets it to 0. |
| `MG_RT_PACKED_WINDOW` | 10 | The largest window that the decoder accepts, as a base-2 logarithm. A document that needs a larger window is refused. |
| `MG_RT_PACKED_MAX` | 262144 | The largest original document that the decoder accepts, in bytes. |

## The format

All numbers are little endian. A packed document is a header and a body.

| Offset | Size | Field | Meaning |
|---|---|---|---|
| 0 | 2 | magic | The bytes `0x4D 0x5A`, which are `MZ`. A plain document starts with `<` or white space, so the two can't be mixed up. |
| 2 | 1 | version and method | The high 4 bits are the version, which is 1. The low 4 bits are the method: 0 is stored, with no compression, and 1 is LZSS. A decoder refuses a version or method that it doesn't know. |
| 3 | 1 | window | The base-2 logarithm of the window that the encoder used, from 8 to 12. A decoder whose window is smaller refuses the document. The default is 10, which is 1 KB. |
| 4 | 3 | size | The size of the original document in bytes, up to 16 MB. |
| 7 | 2 | checksum | CRC-16/CCITT-FALSE of the original document: polynomial `0x1021`, start value `0xFFFF`, no reflection, no final XOR. |
| 9 | n | body | The packed bytes. They end where the data ends. |

The header is 9 bytes. A decoder checks the checksum after the last byte, and
reports `MG_RT_E_READ` if it doesn't match. It refuses a
document whose `size` is larger than `MG_RT_PACKED_MAX`, or whose `window` is
larger than `MG_RT_PACKED_WINDOW`.

### The body for method 1, LZSS

The body is a series of groups. Each group is one flag byte and then up to 8
items. The items follow in the order of the flag bits, starting at bit 0, which
is the lowest.

- A flag bit of 1 means a **literal**. One byte follows, and the decoder copies
  it to the output.
- A flag bit of 0 means a **match**. Two bytes follow, `a` then `b`. The
  distance is `(a | ((b >> 4) << 8)) + 1`, from 1 to 4096. The length is
  `(b & 15) + 3`, from 3 to 18. The decoder copies `length` bytes, starting
  `distance` bytes back in the output. The copy goes one byte at a time, so
  the distance can be less than the length, which repeats a pattern.
- The last group can have fewer than 8 items. The data ends after the last item
  that the body holds.
- A match with a distance past the start of the output is an error.

A decoder keeps the last `2^window` bytes of its output. An encoder must not use
a distance larger than that.

### Method 0, stored

The body is the original document. It is for a document that doesn't get smaller,
and it still has the checksum.

## The encoder

The reference encoder is `rt/tools/mg_rt_pack.c`, with the header
`rt/tools/mg_rt_pack.h`. It needs only the C library. A tool such as Studio
links it, or ports it, which is about 50 lines:

```c
#include "mg_rt_pack.h"

size_t cap = mg_rt_pack_bound(size);                 /* the buffer size */
uint8_t *out = malloc(cap);
size_t n = mg_rt_pack(doc, size, out, 10);           /* a window of 1 KB */
/* write out[0..n) as the packed document */
```

`mg_rt_pack()` searches the whole window for the longest match, with the
nearest one winning a tie, and it falls back to method 0 when packing doesn't
make the document smaller. A smarter encoder can save a few percent, and
any encoder that follows the format works with the same decoder. An encoder
must not use a window larger than the device accepts, which is 10 unless the
firmware sets `MG_RT_PACKED_WINDOW`.

`tests/test_rt_packed.c` checks the encoder against the decoder on the six
documents in `examples/runtime` and `studio/tests/export`. It covers each
window from 256 B to 1 KB, loading from memory and from external storage, a
wrong checksum, a damaged and a truncated body, a version and a window that the
decoder doesn't know, a wrong magic, a document that is stored, and a fuzzer that
mutates the packed bytes. The tests pass under ASan and UBSan.

## Open questions

- A shared dictionary of XML words would help the small documents, but it costs
  1 KB of flash, so it needs a firmware that has more than 6 KB of documents. If
  you want it, it is a flag in the method byte and no other change to the format.
- The ratios come from six small documents, so run the same measurement on a
  real, large export before you rely on the saving.
