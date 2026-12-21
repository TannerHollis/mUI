/* SPDX-License-Identifier: Apache-2.0 */
/* Data assets by name. A firmware that calls none of this links none of it. */
#include <string.h>

#include "mui/mui_rt_assets.h"

/* A handle of the list. A handle of the bundle is the entry's place plus 1. */
#define LISTED 0x40000000

static const mui_rt_asset_entry_t *g_list;
static size_t g_count;
static const mui_bundle_t *g_bundle;

void mui_rt_assets_list(const mui_rt_asset_entry_t *list, size_t count)
{
    g_list = list;
    g_count = list ? count : 0;
}

void mui_rt_assets_bundle(const mui_bundle_t *bundle) { g_bundle = bundle; }

int32_t mui_rt_asset(const char *name)
{
    for (size_t i = 0; i < g_count; i++)
        if (!strcmp(g_list[i].name, name)) return LISTED + (int32_t)i;
    return g_bundle ? mui_bundle_index(g_bundle, name, MUI_BUNDLE_DATA) + 1 : 0;
}

bool mui_rt_asset_at(int32_t handle, mui_asset_t *out, uint32_t *size)
{
    if (handle >= LISTED) {
        uint32_t i = (uint32_t)(handle - LISTED);
        if (i >= g_count) return false;
        *out = g_list[i].asset;
        *size = g_list[i].size;
        return true;
    }
    return handle > 0 && g_bundle && mui_bundle_at(g_bundle, handle - 1, MUI_BUNDLE_DATA, out, size);
}

bool mui_rt_asset_verify(int32_t handle)
{
    mui_asset_t a;
    uint32_t size, crc = 0xFFFFFFFFu;
    uint8_t chunk[32];
    if (!mui_rt_asset_at(handle, &a, &size)) return false;
    for (uint32_t at = 0; at < size; at += sizeof chunk) {
        uint32_t len = size - at < sizeof chunk ? size - at : (uint32_t)sizeof chunk;
        mui_asset_read(&a, at, chunk, len);
        crc = mui_bundle_crc(crc, chunk, len);
    }
    mui_asset_read(&a, size, chunk, 4);
    return ~crc == ((uint32_t)chunk[0] | ((uint32_t)chunk[1] << 8) | ((uint32_t)chunk[2] << 16) |
                    ((uint32_t)chunk[3] << 24));
}
