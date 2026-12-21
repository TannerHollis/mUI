/* SPDX-License-Identifier: Apache-2.0 */
/* Builds the table and the sections of a bundle. It runs on the host. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mui/mui_bundle.h"

typedef struct {
    uint32_t hash;
    const mui_bundle_item_t *item;
} sorted_t;

static int order(const void *a, const void *b)
{
    const sorted_t *x = (const sorted_t *)a, *y = (const sorted_t *)b;
    if (x->hash != y->hash) return x->hash < y->hash ? -1 : 1;
    return (int)x->item->kind - (int)y->item->kind;
}

static void le32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

/* Writes the CRC of the bytes from 12 to the end of the table */
static void seal(uint8_t *table, uint32_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (uint32_t i = 12; i < size; i++) {
        crc ^= table[i];
        for (int bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    le32(table + 8, ~crc);
}

uint32_t mui_bundle_data_crc(const void *data, uint32_t size)
{
    uint32_t crc = 0xFFFFFFFFu;
    for (const uint8_t *p = (const uint8_t *)data; size; size--) {
        crc ^= *p++;
        for (int bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

bool mui_bundle_write(const mui_bundle_item_t *items, size_t count, const uint32_t align[MUI_BUNDLE_SECTIONS],
                      mui_bundle_image_t *out)
{
    memset(out, 0, sizeof *out);
    if (count > 65535u) { snprintf(out->error, sizeof out->error, "too many entries"); return false; }
    sorted_t *s = (sorted_t *)malloc((count ? count : 1) * sizeof *s);
    out->table_size = (uint32_t)(36 + count * 16);
    out->table = (uint8_t *)calloc(1, out->table_size);
    if (!s || !out->table) goto memory;
    for (size_t i = 0; i < count; i++) {
        if (items[i].section >= MUI_BUNDLE_SECTIONS) {
            snprintf(out->error, sizeof out->error, "`%.40s` has no such section", items[i].name);
            goto fail;
        }
        s[i].hash = mui_bundle_hash(items[i].name);
        s[i].item = &items[i];
    }
    qsort(s, count, sizeof *s, order);
    for (size_t i = 0; i < count; i++) {
        const mui_bundle_item_t *it = s[i].item;
        if (i && !order(&s[i - 1], &s[i])) {
            snprintf(out->error, sizeof out->error, "`%.23s` and `%.23s` can't both be in the bundle: rename one",
                     s[i - 1].item->name, it->name);
            goto fail;
        }
        uint32_t at = (out->section_size[it->section] + 3u) & ~3u;
        uint32_t tail = it->kind == MUI_BUNDLE_DATA ? 4u : 0u;     /* its CRC */
        if (at > 0x7FFFFFF0u || it->size > 0x7FFFFFF0u - at) { snprintf(out->error, sizeof out->error, "a section is too large"); goto fail; }
        uint8_t *grown = (uint8_t *)realloc(out->section[it->section], (size_t)at + it->size + tail + 1);
        if (!grown) goto memory;
        out->section[it->section] = grown;
        memset(grown + out->section_size[it->section], 0, at - out->section_size[it->section]);
        if (it->size) memcpy(grown + at, it->data, it->size);
        if (tail) le32(grown + at + it->size, mui_bundle_data_crc(it->data, it->size));
        out->section_size[it->section] = at + it->size + tail;
        uint8_t *e = out->table + 36 + i * 16;
        le32(e, s[i].hash);
        le32(e + 4, at);
        le32(e + 8, it->size);
        e[12] = it->kind;
        e[13] = it->section;
        e[14] = it->screen;
    }
    memcpy(out->table, "MUB1", 4);
    out->table[4] = MUI_BUNDLE_VERSION;
    out->table[5] = MUI_BUNDLE_SECTIONS;
    out->table[6] = (uint8_t)count;
    out->table[7] = (uint8_t)(count >> 8);
    /* one file: the table, then the sections, whose places its header gives */
    uint32_t at[MUI_BUNDLE_SECTIONS] = { 0 }, total = out->table_size;
    for (int i = 0; i < MUI_BUNDLE_SECTIONS; i++) {
        uint32_t a = align && align[i] ? align[i] : 4u;
        if (!out->section_size[i]) continue;
        if (a < 4u || (a & (a - 1u)) || a > 0x100000u) {
            snprintf(out->error, sizeof out->error, "an alignment is a power of 2, from 4 to 1 MB");
            goto fail;
        }
        total = (total + a - 1u) & ~(a - 1u);
        if (out->section_size[i] > 0x7FFFFFFFu - total) {
            snprintf(out->error, sizeof out->error, "the bundle is too large");
            goto fail;
        }
        at[i] = out->section_offset[i] = total;
        total += out->section_size[i];
    }
    out->file = (uint8_t *)calloc(1, total);
    if (!out->file) goto memory;
    out->file_size = total;
    le32(out->table + 12, total);
    seal(out->table, out->table_size);              /* a split bundle has no places in its header */
    memcpy(out->file, out->table, out->table_size);
    for (int i = 0; i < MUI_BUNDLE_SECTIONS; i++) {
        le32(out->file + 16 + 4 * i, at[i]);
        if (at[i]) memcpy(out->file + at[i], out->section[i], out->section_size[i]);
    }
    seal(out->file, out->table_size);
    free(s);
    return true;
memory:
    snprintf(out->error, sizeof out->error, "out of memory");
fail:
    free(s);
    return false;
}

void mui_bundle_free(mui_bundle_image_t *out)
{
    free(out->file);
    free(out->table);
    for (int i = 0; i < MUI_BUNDLE_SECTIONS; i++) free(out->section[i]);
    memset(out, 0, sizeof *out);
}
