/* SPDX-License-Identifier: Apache-2.0 */
/* Pages: named documents that a script or the firmware can switch between. */
#include <string.h>

#include "mui/mui_rt.h"

#if MUI_USE_PAGES

#if MUI_USE_SCRIPTS
#define NAV_LOG(text) mui_rt_log(text)
#else
#define NAV_LOG(text) ((void)(text))
#endif

typedef enum { NAV_NONE, NAV_GO, NAV_BACK } nav_op_t;

static mui_rt_page_t g_pages;
static void *g_pages_user;
static mui_obj_t *g_parent;
static mui_rt_doc_t *g_current;
static char g_name[MUI_MAX_PAGE_NAME];
static char g_stack[MUI_MAX_BACK][MUI_MAX_PAGE_NAME];
static uint8_t g_depth;
static nav_op_t g_op;
static char g_target[MUI_MAX_PAGE_NAME];
/* Another place to look before `g_pages`, such as a bundle. With no parent, it says whether it has the page. */
static bool (*g_source)(const char *, mui_obj_t *, mui_rt_doc_t **, mui_rt_error_t *);

void mui_rt_nav_set_source(bool (*source)(const char *, mui_obj_t *, mui_rt_doc_t **, mui_rt_error_t *));
void mui_rt_nav_set_source(bool (*source)(const char *, mui_obj_t *, mui_rt_doc_t **, mui_rt_error_t *)) { g_source = source; }

/* Told the name of the page that is now shown. A script engine sets it. */
static void (*g_shown)(const char *);

void mui_rt_nav_set_shown(void (*shown)(const char *));
void mui_rt_nav_set_shown(void (*shown)(const char *)) { g_shown = shown; }

void mui_rt_set_pages(mui_rt_page_t pages, void *user)
{
    g_pages = pages;
    g_pages_user = user;
}

void mui_rt_set_page_parent(mui_obj_t *parent) { g_parent = parent; }

mui_rt_doc_t *mui_rt_page(void) { return mui_rt_doc_live(g_current) ? g_current : NULL; }

bool mui_rt_navigate(const char *name)
{
    size_t n = name ? strlen(name) : 0;
    if (!g_pages && !g_source) return false;
    if (!n || n >= MUI_MAX_PAGE_NAME) return false;
    memcpy(g_target, name, n + 1);
    g_op = NAV_GO;
    return true;
}

bool mui_rt_back(void)
{
    if (!g_depth) return false;
    g_op = NAV_BACK;
    return true;
}

/* Loads a page from the page source, with fresh script state */
static mui_rt_doc_t *load_page(const char *name)
{
    mui_rt_error_t err;
    bool sourced = g_source && g_source(name, NULL, NULL, NULL);
    size_t len = 0;
    const void *screen = !sourced && g_pages ? g_pages(name, &len, g_pages_user) : NULL;
    if (!screen && !sourced) {
        NAV_LOG("no such page");
        return NULL;
    }
#if MUI_USE_SCRIPTS
#if MUI_USE_TIMERS
    mui_rt_timer_cancel_all();          /* timers belong to a page, and its scripts may start new ones */
#endif
    mui_rt_reset_scripts();             /* so does the namespace: every page starts clean */
#endif
    mui_obj_t *parent = g_parent ? g_parent : mui_screen();
    mui_rt_doc_t *doc = NULL;
    if (sourced) g_source(name, parent, &doc, &err);
    else {
        const mui_asset_t asset = MUI_ASSET_MEM(screen);
        doc = mui_rt_load_screen(parent, &asset, (uint32_t)len, &err);
    }
    if (!doc) NAV_LOG(mui_rt_error_text(&err));
    return doc;
}

/* Swaps the current page for another. The old page goes first, so the memory
 * holds one page at a time. If the new page fails to load, the old one comes
 * back, loaded again: it fits, because a failed load gives back all it took. */
static bool show(const char *name)
{
    size_t len = 0;
    if (!(g_source && g_source(name, NULL, NULL, NULL)) && !(g_pages && g_pages(name, &len, g_pages_user))) {
        NAV_LOG("no such page");        /* the old page stays as it is */
        return false;
    }
    mui_rt_doc_t *old = mui_rt_page();
    char old_name[MUI_MAX_PAGE_NAME];
    memcpy(old_name, g_name, sizeof old_name);
    if (old) mui_rt_unload(old);
    g_current = NULL;
    mui_rt_doc_t *doc = load_page(name);
    if (!doc) {
        if (old) {
            mui_rt_doc_t *again = load_page(old_name);
            g_current = again;
            if (again && g_shown) g_shown(old_name);
        }
        return false;
    }
    g_current = doc;
    memcpy(g_name, name, strlen(name) + 1);
    if (g_shown) g_shown(g_name);
    return true;
}

void mui_rt_poll(void)
{
    nav_op_t op = g_op;
    g_op = NAV_NONE;
    if (op == NAV_GO) {
        char previous[MUI_MAX_PAGE_NAME];
        memcpy(previous, g_name, sizeof previous);
        bool had = mui_rt_page() != NULL;
        if (show(g_target) && had) {
            if (g_depth == MUI_MAX_BACK) {                  /* the oldest page is forgotten */
                memmove(g_stack[0], g_stack[1], sizeof g_stack - sizeof g_stack[0]);
                g_depth--;
            }
            memcpy(g_stack[g_depth++], previous, sizeof previous);
        }
    } else if (op == NAV_BACK && g_depth) {
        char name[MUI_MAX_PAGE_NAME];
        memcpy(name, g_stack[g_depth - 1], sizeof name);
        if (show(name)) g_depth--;
    }
}

#endif /* MUI_USE_PAGES */
