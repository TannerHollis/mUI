/* SPDX-License-Identifier: Apache-2.0 */
/* Loads screen text in a test as a build and a device do: the PC compiles it,
 * and the runtime loads the compiled screen. */
#ifndef LOAD_TEXT_H
#define LOAD_TEXT_H

#include <stdlib.h>
#include <string.h>

#include <mui/mui_bundle.h>
#include <mui/mui_rt.h>

static inline mui_rt_doc_t *load_text(mui_obj_t *parent, const char *text, size_t len, mui_rt_error_t *error)
{
    uint8_t *screen = NULL;
    uint32_t size = 0;
    char why[96];
    if (!mui_bundle_compile_screen(text, len, &screen, &size, why)) {
        if (error) memset(error, 0, sizeof *error);     /* the build reports this, not the runtime */
        return NULL;
    }
    const mui_asset_t asset = MUI_ASSET_MEM(screen);
    mui_rt_doc_t *doc = mui_rt_load_screen(parent, &asset, size, error);
    free(screen);                       /* the document holds its own copies */
    return doc;
}

#endif
