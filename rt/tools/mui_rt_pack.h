/* The reference encoder for packed documents. A tool such as mUI Studio links
 * `mui_rt_pack.c` or ports it. It needs only the C library, and it never runs on
 * the device. The format is in `docs/COMPRESSED_DOCUMENTS.md`. */
#ifndef MUI_RT_PACK_H
#define MUI_RT_PACK_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Returns the size of the buffer that `mui_rt_pack()` needs for a document of
 * `size` bytes. */
size_t mui_rt_pack_bound(size_t size);

/* Packs a document into `out`, which must have `mui_rt_pack_bound(size)` bytes.
 * `window_log2` is the base-2 logarithm of the window, from 8 to 12. The device
 * must have a window at least this large, and the default of a device is 10.
 * The function stores the document with no compression if packing doesn't make
 * it smaller. Returns the number of bytes it wrote, or 0 if a parameter is
 * wrong or the document is larger than 16 MB. */
size_t mui_rt_pack(const uint8_t *doc, size_t size, uint8_t *out, unsigned window_log2);

/* The checksum of the format: CRC-16/CCITT-FALSE. Start with 0xFFFF. */
uint16_t mui_rt_pack_crc16(uint16_t crc, const uint8_t *data, size_t size);

#ifdef __cplusplus
}
#endif
#endif
