/* SPDX-License-Identifier: Apache-2.0 */
/* Data assets: files of your project that scripts and firmware read by name.
 * They're in a bundle, or in a list that you give. */
#ifndef MUI_RT_ASSETS_H
#define MUI_RT_ASSETS_H

#include "mui/mui_bundle.h"

#ifdef __cplusplus
extern "C" {
#endif

/* A data asset that isn't in a bundle. For `mui_rt_asset_verify()`, its bytes
 * are followed by their CRC-32, which `mui_bundle_data_crc()` computes. */
typedef struct {
    const char *name;
    mui_asset_t asset;
    uint32_t size;          /* Without the CRC. */
} mui_rt_asset_entry_t;

/* Gives the data assets that aren't in a bundle. `list` must stay valid. NULL
 * removes them. A name in the list wins over one in the bundle. Call it from
 * the main loop. */
void mui_rt_assets_list(const mui_rt_asset_entry_t *list, size_t count);

/* Gives the bundle whose data entries are assets. `bundle` must stay valid.
 * NULL removes it. `mui_rt_sc_start()` calls it. Call it from the main loop. */
void mui_rt_assets_bundle(const mui_bundle_t *bundle);

/* The handle of an asset, or 0 if there is none with this name. It reads from
 * storage, so call it from the main loop. */
int32_t mui_rt_asset(const char *name);

/* Where the asset of a handle is, and its size. Read it with `mui_asset_read()`,
 * or through `out->mem` if the CPU can address it. Returns false for a bad
 * handle. It reads from storage, so call it from the main loop. */
bool mui_rt_asset_at(int32_t handle, mui_asset_t *out, uint32_t *size);

/* Reads the whole asset and checks it against its CRC. Returns false for a bad
 * handle or damaged data. It reads from storage, so call it from the main
 * loop. */
bool mui_rt_asset_verify(int32_t handle);

#ifdef __cplusplus
}
#endif
#endif
