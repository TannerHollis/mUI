/* Reads a bundle. It keeps no copy of the table: it reads one record at a time. */
#include <string.h>

#include "mui/mui_bundle.h"

#define HEADER 36
#define ENTRY  16

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

uint32_t mui_bundle_hash(const char *name)
{
    uint32_t h = 2166136261u;           /* FNV-1a */
    while (*name) h = (h ^ (uint8_t)*name++) * 16777619u;
    return h;
}

uint32_t mui_bundle_crc(uint32_t crc, const void *data, uint32_t len)
{
    for (const uint8_t *p = (const uint8_t *)data; len; len--) {
        crc ^= *p++;
        for (int bit = 0; bit < 8; bit++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return crc;
}

/* The number of entries, or -1 if this isn't a bundle */
static int32_t header(const mui_bundle_t *b, uint8_t h[HEADER])
{
    mui_asset_read(&b->table, 0, h, HEADER);
    if (memcmp(h, "MUB1", 4) || h[4] != 3 || h[5] != MUI_BUNDLE_SECTIONS) return -1;
    return (int32_t)(h[6] | (h[7] << 8));
}

bool mui_bundle_open(mui_bundle_t *bundle, const mui_asset_t *file)
{
    uint8_t h[HEADER];
    bundle->table = *file;
    int32_t n = header(bundle, h);
    uint32_t size = rd32(h + 12), tables = HEADER + (uint32_t)(n < 0 ? 0 : n) * ENTRY;
    if (n < 0 || size < tables) return false;
    for (int i = 0; i < MUI_BUNDLE_SECTIONS; i++) {
        uint32_t at = rd32(h + 16 + 4 * i);
        if (at && (at < tables || at > size)) return false;
        bundle->section[i].mem = file->mem && at ? file->mem + at : NULL;
        bundle->section[i].addr = !file->mem && at ? file->addr + at : 0;
    }
    return mui_bundle_check(bundle);
}

bool mui_bundle_check(const mui_bundle_t *bundle)
{
    uint8_t h[HEADER], chunk[ENTRY];
    int32_t n = header(bundle, h);
    if (n < 0) return false;
    uint32_t crc = 0xFFFFFFFFu;
    /* everything after the CRC: the size and the places of the sections, then the entries */
    uint32_t end = HEADER + (uint32_t)n * ENTRY;
    for (uint32_t at = 12; at < end; at += ENTRY) {
        uint32_t len = end - at < ENTRY ? end - at : ENTRY;
        mui_asset_read(&bundle->table, at, chunk, len);
        crc = mui_bundle_crc(crc, chunk, len);
    }
    return ~crc == rd32(h + 8);
}

/* Reads the entry of a name and a kind into `e`. Returns its place, or -1. */
static int32_t lookup(const mui_bundle_t *bundle, const char *name, uint8_t kind, uint8_t e[ENTRY])
{
    uint8_t h[HEADER];
    int32_t lo = 0, hi = header(bundle, h);
    uint32_t want = mui_bundle_hash(name);
    while (lo < hi) {                   /* the table is sorted by hash, then kind */
        int32_t mid = lo + (hi - lo) / 2;
        mui_asset_read(&bundle->table, HEADER + (uint32_t)mid * ENTRY, e, ENTRY);
        uint32_t hash = rd32(e);
        if (hash < want || (hash == want && e[12] < kind)) lo = mid + 1;
        else if (hash > want || e[12] > kind) hi = mid;
        else return mid;
    }
    return -1;
}

bool mui_bundle_find(const mui_bundle_t *bundle, const char *name, uint8_t kind, mui_asset_t *out, uint32_t *size)
{
    uint8_t e[ENTRY];
    return mui_bundle_at(bundle, lookup(bundle, name, kind, e), kind, out, size);
}

int32_t mui_bundle_index(const mui_bundle_t *bundle, const char *name, uint8_t kind)
{
    uint8_t e[ENTRY];
    return lookup(bundle, name, kind, e);
}

bool mui_bundle_at(const mui_bundle_t *bundle, int32_t index, uint8_t kind, mui_asset_t *out, uint32_t *size)
{
    uint8_t h[HEADER], e[ENTRY];
    if (index < 0 || index >= header(bundle, h)) return false;
    mui_asset_read(&bundle->table, HEADER + (uint32_t)index * ENTRY, e, ENTRY);
    if (e[12] != kind || e[13] >= MUI_BUNDLE_SECTIONS) return false;
    const mui_asset_t *s = &bundle->section[e[13]];
    out->mem = s->mem ? s->mem + rd32(e + 4) : NULL;
    out->addr = s->mem ? 0 : s->addr + rd32(e + 4);
    *size = rd32(e + 8);
    return true;
}

uint8_t mui_bundle_screen(const mui_bundle_t *bundle, const char *name)
{
    uint8_t e[ENTRY];
    return lookup(bundle, name, MUI_BUNDLE_SCREEN, e) >= 0 || lookup(bundle, name, MUI_BUNDLE_XML, e) >= 0 ? e[14] : 0;
}

#if MUI_RT_PAGES

static const mui_bundle_t *g_bundle;

/* With no parent, says whether the bundle has the page */
static bool load_from_bundle(const char *name, mui_obj_t *parent, mui_rt_doc_t **doc, mui_rt_error_t *error)
{
    mui_asset_t asset;
    uint32_t size;
#if MUI_RT_BINARY
    /* a compiled screen wins over XML of the same name */
    if (mui_bundle_find(g_bundle, name, MUI_BUNDLE_SCREEN, &asset, &size)) {
        if (parent) *doc = mui_rt_load_screen(parent, &asset, size, error);
        return true;
    }
#endif
#if MUI_RT_XML
    if (!mui_bundle_find(g_bundle, name, MUI_BUNDLE_XML, &asset, &size)) return false;
    if (!parent) return true;
#if MUI_RT_PACKED
    *doc = mui_rt_load_packed(parent, &asset, size, error);     /* plain XML too */
#else
    *doc = mui_rt_load_asset(parent, &asset, size, error);
#endif
    return true;
#else
    (void)doc; (void)error; (void)asset; (void)size;
    return false;
#endif
}

/* In mui_rt_nav.c. A firmware that never sets a bundle links none of this file. */
void mui_rt_nav_set_source(bool (*source)(const char *, mui_obj_t *, mui_rt_doc_t **, mui_rt_error_t *));

bool mui_rt_set_bundle(const mui_bundle_t *bundle)
{
    if (bundle && !mui_bundle_check(bundle)) return false;
    g_bundle = bundle;
    mui_rt_nav_set_source(bundle ? load_from_bundle : NULL);
    return true;
}

#endif
