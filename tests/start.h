/* SPDX-License-Identifier: Apache-2.0 */
/* Starts the library for a test of the runtime, as a program does, with memory from
 * `malloc()`. `live` counts the blocks that the library holds. */
#ifndef START_H
#define START_H

#include <stdlib.h>
#include <string.h>

#include <mui/mui.h>

static int live;
static inline void *start_alloc(size_t n) { live++; return malloc(n); }
static inline void start_free(void *p) { if (p) live--; free(p); }

static inline bool start_display(int width, int height, int lines,
                                 void (*flush)(void *, const mui_rect_t *, const uint8_t *, uint32_t),
                                 const mui_font_t *font, const mui_storage_t *storage)
{
    mui_config_t c;
    memset(&c, 0, sizeof c);
    c.width = (int16_t)width;
    c.height = (int16_t)height;
    c.band_lines = (uint16_t)lines;
    c.flush = flush;
    c.font = font;
    c.storage = storage;
    c.alloc = start_alloc;
    c.free = start_free;
    return mui_begin(&c);
}

#endif
