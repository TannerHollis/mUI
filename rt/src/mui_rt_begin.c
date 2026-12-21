/* SPDX-License-Identifier: Apache-2.0 */
/* The start of the runtime from one structure, on top of the calls that it replaces.
 * A firmware that makes those calls itself doesn't link this file. */
#include <string.h>

#include "mui_rt_internal.h"
#include "mui/mui_rt_sc.h"

#if MUI_USE_PAGES

#if MUI_USE_SCRIPTS
/* A bundle doesn't need scripts */
static bool start_scripts(const mui_rt_app_t *app, const mui_bundle_t *bundle)
{
    mui_rt_sc_config_t c;
    memset(&c, 0, sizeof c);
    c.memory = app->script.ptr;
    c.memory_size = app->script.size;
    c.extra = app->script_extra;
    c.boards = app->boards;
    c.board_count = app->board_count;
    c.load = app->load;
    c.save = app->save;
    c.user = app->user;
    c.step_limit = app->step_limit;
    if (mui_bundle_index(bundle, "main", MUI_BUNDLE_SCRIPT) < 0) return true;
    const mui_sc_status_t status = mui_rt_sc_start(bundle, &c);
    if (status == MUI_SC_OK) return true;
    mui_rt_log_about("scripts", mui_sc_status_text(status), NULL);
    return false;
}
#endif

static bool start(const mui_rt_app_t *app)
{
    static mui_bundle_t opened;
    const mui_bundle_t *bundle = app->opened;
    if (app->tags) mui_rt_register(app->tags, app->tag_count);
    if (app->handlers) mui_rt_set_handlers(app->handlers, app->handler_count);
    if (app->resolve) mui_rt_set_resolver(app->resolve, app->user);
    if (app->log) mui_rt_set_log(app->log);
    if (!bundle && app->bundle) {
        const mui_asset_t file = MUI_ASSET_MEM(app->bundle);
        bundle = mui_bundle_open(&opened, &file) ? &opened : NULL;
    }
    if (bundle ? !mui_rt_set_bundle(bundle) : app->bundle != NULL) {
        mui_rt_log("the bundle is damaged, or is for another version");
        return false;
    }
#if MUI_USE_SCRIPTS
    if (bundle && !start_scripts(app, bundle)) return false;
#endif
    if (!app->start) return true;
    if (!mui_rt_navigate(app->start)) mui_rt_log("no such page");
    mui_rt_poll();
    return mui_rt_page() != NULL;
}

bool mui_rt_begin(const mui_rt_app_t *app)
{
    mui_rt_end();
    if (app && start(app)) return true;
    mui_rt_end();
    return false;
}

#endif /* MUI_USE_PAGES */
