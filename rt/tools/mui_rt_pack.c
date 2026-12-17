#include "mui_rt_pack.h"

#include <string.h>

uint16_t mui_rt_pack_crc16(uint16_t crc, const uint8_t *data, size_t size)
{
    while (size--) {
        crc ^= (uint16_t)((uint16_t)*data++ << 8);
        for (int i = 0; i < 8; i++) crc = (crc & 0x8000) ? (uint16_t)((crc << 1) ^ 0x1021) : (uint16_t)(crc << 1);
    }
    return crc;
}

size_t mui_rt_pack_bound(size_t size) { return 9 + size + size / 8 + 2; }

size_t mui_rt_pack(const uint8_t *doc, size_t size, uint8_t *out, unsigned window_log2)
{
    size_t window = (size_t)1 << window_log2, i = 0, o = 9, flag_at = 0;
    unsigned used = 8;                                  /* items in the current group */
    uint16_t crc;

    if (window_log2 < 8 || window_log2 > 12 || size > 0xFFFFFFu) return 0;
    crc = mui_rt_pack_crc16(0xFFFF, doc, size);
    while (i < size) {
        size_t best = 0, dist = 0, from = i > window ? i - window : 0;
        for (size_t j = i; j-- > from; ) {              /* the nearest match of the longest length */
            size_t l = 0;
            while (l < 18 && i + l < size && doc[j + l] == doc[i + l]) l++;
            if (l > best) { best = l; dist = i - j; if (l == 18) break; }
        }
        if (used == 8) { flag_at = o++; out[flag_at] = 0; used = 0; }
        if (best >= 3) {
            out[o++] = (uint8_t)((dist - 1) & 0xFF);
            out[o++] = (uint8_t)((((dist - 1) >> 8) << 4) | (best - 3));
            i += best;
        } else {
            out[flag_at] = (uint8_t)(out[flag_at] | (1u << used));
            out[o++] = doc[i++];
        }
        used++;
    }
    out[0] = 'M'; out[1] = 'Z';
    out[4] = (uint8_t)size; out[5] = (uint8_t)(size >> 8); out[6] = (uint8_t)(size >> 16);
    out[7] = (uint8_t)crc; out[8] = (uint8_t)(crc >> 8);
    if (o >= 9 + size) {                                /* no gain: store the document */
        out[2] = 0x10;
        out[3] = (uint8_t)window_log2;
        if (size) memcpy(out + 9, doc, size);
        return 9 + size;
    }
    out[2] = 0x11;
    out[3] = (uint8_t)window_log2;
    return o;
}
