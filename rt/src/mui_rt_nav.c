/* SPDX-License-Identifier: Apache-2.0 */
/* Pages: named documents that a script or the firmware can switch between. */
#include <string.h>

#include "mui_rt_internal.h"

#if MUI_USE_PAGES

typedef enum { NAV_NONE, NAV_GO, NAV_BACK } nav_op_t;

/* One structure costs less code than separate variables. See `storage_state` in mui_asset.c. */
static struct nav_state {
    uint8_t depth;                              /* pages in `stack` */
    nav_op_t op;                                /* what the next tick does */
    mui_rt_page_t pages;
    void *pages_user;
    const mui_rt_source_t *source;              /* a bundle, which comes before `pages` */
    void (*shown)(const char *);
    mui_obj_t *parent;
    mui_rt_doc_t *current;
    char name[MUI_MAX_PAGE_NAME];
    char target[MUI_MAX_PAGE_NAME];
    char stack[MUI_MAX_BACK][MUI_MAX_PAGE_NAME];
} g_nav;

void mui_rt_nav_set_source(const mui_rt_source_t *source) { g_nav.source = source; }

void mui_rt_nav_set_shown(void (*shown)(const char *)) { g_nav.shown = shown; }

void mui_rt_set_pages(mui_rt_page_t pages, void *user)
{
    g_nav.pages = pages;
    g_nav.pages_user = user;
}

void mui_rt_set_page_parent(mui_obj_t *parent) { g_nav.parent = parent; }

mui_rt_doc_t *mui_rt_page(void) { return mui_rt_doc_live(g_nav.current) ? g_nav.current : NULL; }

bool mui_rt_navigate(const char *name)
{
    size_t n = name ? strlen(name) : 0;
    if (!g_nav.pages && !g_nav.source) return false;
    if (!n || n >= MUI_MAX_PAGE_NAME) return false;
    memcpy(g_nav.target, name, n + 1);
    g_nav.op = NAV_GO;
    mui_rt_attach();
    return true;
}

bool mui_rt_back(void)
{
    if (!g_nav.depth) return false;
    g_nav.op = NAV_BACK;
    return true;
}

/* Loads a page from the page source, with fresh script state */
static mui_rt_doc_t *load_page(const char *name)
{
    mui_rt_error_t err;
    bool sourced = g_nav.source && g_nav.source->page(name, NULL, NULL, NULL);
    size_t len = 0;
    const void *screen = !sourced && g_nav.pages ? g_nav.pages(name, &len, g_nav.pages_user) : NULL;
    if (!screen && !sourced) {
        mui_rt_log("no such page");
        return NULL;
    }
#if MUI_USE_SCRIPTS
#if MUI_USE_TIMERS
    mui_rt_timer_cancel_all();          /* timers belong to a page, and its scripts may start new ones */
#endif
    mui_rt_reset_scripts();             /* so does the namespace: every page starts clean */
#endif
    mui_obj_t *parent = g_nav.parent ? g_nav.parent : mui_screen();
    mui_rt_doc_t *doc = NULL;
    if (sourced) g_nav.source->page(name, parent, &doc, &err);
    else {
        const mui_asset_t asset = MUI_ASSET_MEM(screen);
        doc = mui_rt_load_screen(parent, &asset, (uint32_t)len, &err);
    }
    if (!doc) mui_rt_log_about(name, mui_rt_error_text(&err), err.tag);
    return doc;
}

/* Swaps the current page for another. The old page goes first, so the memory
 * holds one page at a time. If the new page fails to load, the old one comes
 * back, loaded again: it fits, because a failed load gives back all it took. */
static bool show(const char *name)
{
    size_t len = 0;
    if (!(g_nav.source && g_nav.source->page(name, NULL, NULL, NULL)) &&
        !(g_nav.pages && g_nav.pages(name, &len, g_nav.pages_user))) {
        mui_rt_log("no such page");        /* the old page stays as it is */
        return false;
    }
    mui_rt_doc_t *old = mui_rt_page();
    char old_name[MUI_MAX_PAGE_NAME];
    memcpy(old_name, g_nav.name, sizeof old_name);
    if (old) mui_rt_unload(old);
    g_nav.current = NULL;
    mui_rt_doc_t *doc = load_page(name);
    if (!doc) {
        if (old) {
            mui_rt_doc_t *again = load_page(old_name);
            g_nav.current = again;
            if (again && g_nav.shown) g_nav.shown(old_name);
        }
        return false;
    }
    g_nav.current = doc;
    memcpy(g_nav.name, name, strlen(name) + 1);
    if (g_nav.shown) g_nav.shown(g_nav.name);
    return true;
}

/* `mui_rt_end()` unloads the page */
void mui_rt_nav_reset(void)
{
    g_nav.current = NULL;
    g_nav.name[0] = 0;
    g_nav.depth = 0;
    g_nav.op = NAV_NONE;
}

void mui_rt_poll(void)
{
    nav_op_t op = g_nav.op;
    g_nav.op = NAV_NONE;
    if (op == NAV_GO) {
        char previous[MUI_MAX_PAGE_NAME];
        memcpy(previous, g_nav.name, sizeof previous);
        bool had = mui_rt_page() != NULL;
        if (show(g_nav.target) && had) {
            if (g_nav.depth == MUI_MAX_BACK) {                  /* the oldest page is forgotten */
                memmove(g_nav.stack[0], g_nav.stack[1], sizeof g_nav.stack - sizeof g_nav.stack[0]);
                g_nav.depth--;
            }
            memcpy(g_nav.stack[g_nav.depth++], previous, sizeof previous);
        }
    } else if (op == NAV_BACK && g_nav.depth) {
        char name[MUI_MAX_PAGE_NAME];
        memcpy(name, g_nav.stack[g_nav.depth - 1], sizeof name);
        if (show(name)) g_nav.depth--;
    }
}

#endif /* MUI_USE_PAGES */
