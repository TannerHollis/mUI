/* SPDX-License-Identifier: Apache-2.0 */
/* What the files of the runtime share, and nothing else uses. */
#ifndef MUI_RT_INTERNAL_H
#define MUI_RT_INTERNAL_H

#include "mui/mui_bundle.h"

/* The built-in tags of this build by number, in mui_rt_tag_list.c. NULL for one that is off. */
extern const mui_rt_tag_t *const mui_rt_tags[MUI_RT_TAG_COUNT];

/* Where the bundle's things come from. `mui_rt_set_bundle()` sets them, so a firmware
 * that never sets a bundle links none of it. */
typedef struct {
    /* With no parent, says whether the bundle has the page */
    bool (*page)(const char *name, mui_obj_t *parent, mui_rt_doc_t **doc, mui_rt_error_t *error);
    /* `kind` is `MUI_BUNDLE_TEMPLATE`, `MUI_BUNDLE_FONT`, or `MUI_BUNDLE_IMAGE` */
    bool (*find)(const char *name, uint8_t kind, mui_asset_t *asset, uint32_t *size);
} mui_rt_source_t;
void mui_rt_set_source(const mui_rt_source_t *source);

/* Logs "about: what: detail". Each part but the first can be NULL. */
void mui_rt_log_about(const char *about, const char *what, const char *detail);
/* Copies at most `max` bytes, ends the string, and returns the new end */
char *mui_rt_add_text(char *to, const char *text, size_t max);

#if MUI_USE_PAGES
/* The runtime's part of `mui_tick()` and `mui_deinit()`. Everything that needs a tick
 * calls it, so that a program without `mui_rt_begin()` works too. */
void mui_rt_attach(void);
void mui_rt_nav_set_source(const mui_rt_source_t *source);
void mui_rt_nav_set_shown(void (*shown)(const char *name));     /* told the name of the page that now shows */
void mui_rt_nav_reset(void);
#endif

#if MUI_USE_SCRIPTS && MUI_USE_TIMERS
void mui_rt_timers_run(uint32_t ms);
#endif

#endif
