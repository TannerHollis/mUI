/* Builds the table and the sections of a bundle. It runs on the host. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mgui/mg_bundle.h"

typedef struct {
    uint32_t hash;
    const mg_bundle_item_t *item;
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

bool mg_bundle_write(const mg_bundle_item_t *items, size_t count, mg_bundle_image_t *out)
{
    memset(out, 0, sizeof *out);
    if (count > 65535u) { snprintf(out->error, sizeof out->error, "too many entries"); return false; }
    sorted_t *s = (sorted_t *)malloc((count ? count : 1) * sizeof *s);
    out->table_size = (uint32_t)(24 + count * 16);
    out->table = (uint8_t *)calloc(1, out->table_size);
    if (!s || !out->table) goto memory;
    for (size_t i = 0; i < count; i++) {
        if (items[i].section >= MG_BUNDLE_SECTIONS) {
            snprintf(out->error, sizeof out->error, "`%.40s` has no such section", items[i].name);
            goto fail;
        }
        s[i].hash = mg_bundle_hash(items[i].name);
        s[i].item = &items[i];
    }
    qsort(s, count, sizeof *s, order);
    for (size_t i = 0; i < count; i++) {
        const mg_bundle_item_t *it = s[i].item;
        if (i && !order(&s[i - 1], &s[i])) {
            snprintf(out->error, sizeof out->error, "`%.30s` and `%.30s` can't both be in the bundle: rename one",
                     s[i - 1].item->name, it->name);
            goto fail;
        }
        uint32_t at = (out->section_size[it->section] + 3u) & ~3u;
        if (it->size > 0x7FFFFFFFu - at) { snprintf(out->error, sizeof out->error, "a section is too large"); goto fail; }
        uint8_t *grown = (uint8_t *)realloc(out->section[it->section], (size_t)at + it->size + 1);
        if (!grown) goto memory;
        out->section[it->section] = grown;
        memset(grown + out->section_size[it->section], 0, at - out->section_size[it->section]);
        if (it->size) memcpy(grown + at, it->data, it->size);
        out->section_size[it->section] = at + it->size;
        uint8_t *e = out->table + 24 + i * 16;
        le32(e, s[i].hash);
        le32(e + 4, at);
        le32(e + 8, it->size);
        e[12] = it->kind;
        e[13] = it->section;
    }
    memcpy(out->table, "MGB1", 4);
    out->table[4] = 1;
    out->table[5] = MG_BUNDLE_SECTIONS;
    out->table[6] = (uint8_t)count;
    out->table[7] = (uint8_t)(count >> 8);
    {
        uint32_t crc = 0xFFFFFFFFu;
        for (uint32_t i = 24; i < out->table_size; i++) {
            crc ^= out->table[i];
            for (int bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
        }
        le32(out->table + 8, ~crc);
    }
    free(s);
    return true;
memory:
    snprintf(out->error, sizeof out->error, "out of memory");
fail:
    free(s);
    return false;
}

void mg_bundle_free(mg_bundle_image_t *out)
{
    free(out->table);
    for (int i = 0; i < MG_BUNDLE_SECTIONS; i++) free(out->section[i]);
    memset(out, 0, sizeof *out);
}
