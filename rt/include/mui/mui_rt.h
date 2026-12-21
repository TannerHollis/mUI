/* SPDX-License-Identifier: Apache-2.0 */
/* The runtime: it turns a compiled screen into a live widget tree, and serves it.
 *
 * The document is the application. Its elements are widgets, its attributes
 * are properties, and `onclick="name"` attributes connect events to handlers
 * that you register, or, with a script engine, to functions in the document.
 * A tool compiles the markup on your computer, with `mui_bundle_compile_screen()`:
 * the device reads only the compiled operations, and parses no text.
 *
 *   <mui>
 *     <label id="title" x="10" y="8" color="#336699">Hello</label>
 *     <button id="ok" x="10" y="40" w="80" h="28" onclick="on_ok">OK</button>
 *   </mui>
 *
 * Start it with `mui_rt_begin()`, after `mui_begin()`, and call `mui_tick()` once
 * per loop:
 *
 *   const mui_rt_app_t app = { .bundle = app_bundle, .start = "home" };
 *   if (!mui_begin(&config) || !mui_rt_begin(&app)) for (;;) { }
 *
 * Every widget that is in your build has its tag. To make the firmware smaller,
 * turn off the widgets that your screens don't use, with `MUI_USE_*`. */
#ifndef MUI_RT_H
#define MUI_RT_H

#include "mui/mui.h"
#include "mui/mui_sc.h"

typedef struct mui_rt_doc mui_rt_doc_t;

/* ------------------------------------------------------------------- config */

/* The limits. The features are in `mui/mui_features.h`, like the library's. */
#ifndef MUI_MAX_ITEMS
#define MUI_MAX_ITEMS 32         /* The rows that `mui_rt_set_items()` gives one widget. A screen's rows have no limit. */
#endif
#ifndef MUI_MAX_BACK
#define MUI_MAX_BACK 4          /* Pages that `mui_rt_back()` can return to. */
#endif
#ifndef MUI_MAX_PAGE_NAME
#define MUI_MAX_PAGE_NAME 24         /* The longest page name, with its NUL. */
#endif
#ifndef MUI_MAX_TIMERS
#define MUI_MAX_TIMERS 8          /* Timers that run at one time. */
#endif
#ifndef MUI_MAX_TIMER_NAME
#define MUI_MAX_TIMER_NAME 24        /* The longest handler name, with its NUL. */
#endif
#ifndef MUI_MAX_DEPTH
#define MUI_MAX_DEPTH 16         /* How deep a screen's elements nest. Each level takes 12 bytes of stack during a load. */
#endif
#ifndef MUI_MAX_WINDOW
#define MUI_MAX_WINDOW 288           /* The bytes of an operation that a load reads at once from storage that isn't mapped, on the stack. 288 holds the strings of any operation. */
#endif

/* ------------------------------------------------------------------ results */

typedef enum {
    MUI_RT_OK,
    MUI_RT_E_TAG,                   /* An element whose widget is turned off, or a tag of your own that isn't registered. */
    MUI_RT_E_MEMORY,
    MUI_RT_E_ATTR,                  /* The tag can't make its widget. */
    MUI_RT_E_READ,                  /* The screen is damaged, or isn't a screen of this format. */
    MUI_RT_E_FEATURE,               /* The screen needs a feature that this firmware leaves out: `error.tag` names its switch. */
    MUI_RT_E_RESOURCE               /* No font or image has the name in `error.tag`. */
} mui_rt_status_t;

typedef struct {
    mui_rt_status_t status;
    char tag[24];                   /* The tag's number, as "#12", or the name of a switch, a font, or an image. */
} mui_rt_error_t;

/* Returns a short description of an error, such as "bad attribute". The string
 * is constant. Call it from any context. */
const char *mui_rt_error_text(const mui_rt_error_t *error);

/* --------------------------------------------------------------------- tags */

/* The number of each tag in a compiled screen. A tool compiles a tag's name to
 * its number, so the numbers never change, and a new tag takes the next one. */
enum {
    MUI_RT_TAG_MUI, MUI_RT_TAG_PANEL, MUI_RT_TAG_LABEL, MUI_RT_TAG_BUTTON, MUI_RT_TAG_CHECKBOX,
    MUI_RT_TAG_TOGGLE, MUI_RT_TAG_SLIDER, MUI_RT_TAG_PROGRESS, MUI_RT_TAG_SEPARATOR, MUI_RT_TAG_TEXTFIELD,
    MUI_RT_TAG_IMAGE, MUI_RT_TAG_ROW, MUI_RT_TAG_COLUMN, MUI_RT_TAG_GRID, MUI_RT_TAG_TABVIEW,
    MUI_RT_TAG_TAB, MUI_RT_TAG_KEYBOARD, MUI_RT_TAG_DIALOG, MUI_RT_TAG_SCROLLVIEW, MUI_RT_TAG_LISTBOX,
    MUI_RT_TAG_RADIO, MUI_RT_TAG_COMBOBOX, MUI_RT_TAG_TEXTAREA, MUI_RT_TAG_ROLLER, MUI_RT_TAG_ARC,
    MUI_RT_TAG_SPINNER, MUI_RT_TAG_SCROLLBAR, MUI_RT_TAG_TOOLTIP, MUI_RT_TAG_CHART,
    MUI_RT_TAG_COUNT
};

/* The arguments of a tag, in the order and the types that the compiler writes
 * for that tag. A tag reads them in that order. A read past the end returns 0,
 * or an empty string, so damaged data can't make a tag read outside them. In a
 * bundle in mapped memory, the reads come from the bundle itself. In storage that
 * isn't mapped, they come through a window of `MUI_MAX_WINDOW` bytes, and the
 * numbers and bytes after it stream from the storage. */
typedef struct mui_rt_args {
    const uint8_t *at, *end;        /* The bytes in memory now. */
    const mui_asset_t *asset;       /* Storage that isn't mapped, or NULL. */
    uint32_t pos, stop;             /* The next byte in that storage, and the end. */
    uint8_t *window;
} mui_rt_args_t;

/* Reads a byte. Call these from a tag's `create` or `place`. */
uint8_t mui_rt_u8(mui_rt_args_t *args);
/* Reads a 16-bit number. A count or a size that has no sign reads as one too. */
int16_t mui_rt_i16(mui_rt_args_t *args);
/* Reads a 32-bit number, such as a color. */
uint32_t mui_rt_u32(mui_rt_args_t *args);
/* Reads a string. It is valid only during the call: copy it with
 * `mui_rt_keep()` if the widget keeps the pointer. The compiler puts every
 * string of an operation in its first `MUI_MAX_WINDOW` bytes, so the strings of
 * one tag stay valid together, until the tag reads past them. */
const char *mui_rt_str(mui_rt_args_t *args);
/* Copies the next `len` bytes into `dst`, straight from the storage, with no
 * window, for example a list's rows into memory that the widget keeps. Fills
 * the rest of `dst` with zeros past the end. */
void mui_rt_bytes(mui_rt_args_t *args, void *dst, uint32_t len);

#define MUI_RT_FIXED_W 1
#define MUI_RT_FIXED_H 2

/* The first byte of a place, which says the container that it is for */
#define MUI_RT_PLACE_FLEX 0         /* then grow, margin, and the item's own alignment */
#define MUI_RT_PLACE_GRID 1         /* then row, column, row span, column span, and a `mui_align_t` */

typedef struct {
    uint8_t id;                     /* `MUI_RT_TAG_*`: the number that the compiler writes for this tag. */
    /* Creates the widget from the tag's arguments. Return NULL to report
     * `MUI_RT_E_ATTR`. */
    mui_obj_t *(*create)(mui_obj_t *parent, mui_rt_args_t *args);
    /* Optional. Gives the widget the text that is inside its element, which the
     * compiler trimmed. `fixed` has `MUI_RT_FIXED_W` and `MUI_RT_FIXED_H` set for
     * each size that the document gave, so the tag can size the rest to fit the
     * text. */
    void (*text)(mui_obj_t *obj, const char *text, uint8_t fixed);
    /* Optional. Reads (`write` is false) or writes (`write` is true) a number
     * member that only this tag has, such as `selected`. Return true if the
     * object is yours and the member exists. Scripts reach it through
     * `mui_rt_prop_get()` and `mui_rt_prop_set_num()`. Keeping the member here
     * means a firmware that leaves the widget out doesn't link it. */
    bool (*member)(mui_obj_t *obj, const char *name, bool write, int32_t *value);
    /* Optional, for a container. Called for every element that the compiler
     * gives a place, such as a flex item's `grow` or a grid cell's `row`. The
     * first byte of `args` says which container the place is for. If it is this
     * tag's, and `child->parent` is this tag's widget, place the child. Keeping it
     * here means a firmware that leaves the container out doesn't link it. */
    void (*place)(mui_obj_t *child, mui_rt_args_t *args);
} mui_rt_tag_t;

/* The tags that the library provides. Each exists only if its widget is
 * enabled with `MUI_USE_*`. The root tag `mui` makes an invisible container
 * that fills its parent. */
extern const mui_rt_tag_t mui_rt_tag_mui, mui_rt_tag_panel, mui_rt_tag_label, mui_rt_tag_button,
    mui_rt_tag_checkbox, mui_rt_tag_toggle, mui_rt_tag_slider, mui_rt_tag_progress, mui_rt_tag_separator,
    mui_rt_tag_textfield, mui_rt_tag_image, mui_rt_tag_row, mui_rt_tag_column, mui_rt_tag_grid,
    mui_rt_tag_tabview, mui_rt_tag_tab, mui_rt_tag_keyboard, mui_rt_tag_dialog, mui_rt_tag_scrollview,
    mui_rt_tag_listbox, mui_rt_tag_radio, mui_rt_tag_combobox, mui_rt_tag_textarea, mui_rt_tag_roller,
    mui_rt_tag_arc, mui_rt_tag_spinner, mui_rt_tag_scrollbar, mui_rt_tag_tooltip, mui_rt_tag_chart;

/* Makes every `<dialog>` open, so that a designer can draw it. A dialog that has
 * no `open` attribute is closed otherwise. Call it before you load a screen. */
void mui_rt_set_preview(bool on);

/* Adds tags of your own. The built-in tags need no call. The table must stay
 * valid, and another call replaces it. A tag of your own takes a number from 128
 * up, and needs a compiler that writes its arguments. One with the number of a
 * built-in tag replaces that tag. */
void mui_rt_register(const mui_rt_tag_t *const *tags, uint8_t count);

/* ----------------------------------------------------------------- resources */

/* Looks up a font ('f') or an image ('i') by the name that a document uses,
 * as in `<image src="logo"/>`. Return NULL if you don't have it: the runtime then
 * looks in the bundle. */
typedef const void *(*mui_rt_resolve_t)(char kind, const char *name, void *user);
/* Sets the resolver, for fonts and images that aren't in the bundle. Call it
 * before you load a document. Pass NULL to remove it. */
void mui_rt_set_resolver(mui_rt_resolve_t resolve, void *user);

/* Copies a string into memory that lives as long as the document. Use it in a
 * tag's `create` for any widget that keeps the pointer it is given, such as a
 * checkbox. Arguments are only valid during the call. Returns NULL if memory
 * runs out, or if you call it outside `create`. */
const char *mui_rt_keep(const char *text);
/* Makes the document delete `obj` when it unloads. Use it in a tag's `create`
 * for a widget that lives outside the document's tree, such as a popup. It does
 * nothing for an object that is already gone. Returns false if memory runs out,
 * or if you call it outside `create`. */
bool mui_rt_own(mui_obj_t *obj);
/* Like `mui_rt_keep()`, for bytes, for example an array that a widget keeps. The
 * copy is aligned for any type. If `data` is NULL, it allocates `size` bytes and
 * copies nothing. */
const void *mui_rt_keep_data(const void *data, size_t size);

/* Finds a font ('f') or an image ('i') by name: from the resolver, then from the
 * bundle of `mui_rt_set_bundle()`. Custom tags use it in `create`. What comes from
 * the bundle lives as long as the document. Returns NULL if neither has it. */
const void *mui_rt_resolve(char kind, const char *name);

/* ------------------------------------------------------------------ handlers */

/* A handler runs when an element's event fires. `name` is the attribute's
 * value, for example "on_ok". */
typedef void (*mui_rt_handler_t)(mui_obj_t *obj, mui_event_t event, const char *name, void *user);

/* Receives every event of every element that names a handler. A script engine
 * installs itself here. */
void mui_rt_set_dispatch(mui_rt_handler_t dispatch, void *user);

typedef struct { const char *name; mui_event_cb_t cb; } mui_rt_handler_entry_t;

/* Sets the callbacks in C that `onclick="name"` and its siblings call, with `obj`,
 * the event, and a NULL `user`. With scripts, a function of the script that has the
 * name comes first. The table must stay valid. */
void mui_rt_set_handlers(const mui_rt_handler_entry_t *table, uint8_t count);
/* Calls the callback of the table that has this name. Returns false if none does. */
bool mui_rt_call_handler(mui_obj_t *obj, mui_event_t event, const char *name);

/* ----------------------------------------------------------------------- log */

/* Receives the errors of the runtime and of the scripts, and the text that scripts
 * print. Call it with NULL to turn the log off. */
typedef void (*mui_rt_log_t)(const char *text);
/* Sets the log function. Call it from the main loop. */
void mui_rt_set_log(mui_rt_log_t log);
/* Sends a line to the log function, if there is one. Call it from the main loop. */
void mui_rt_log(const char *text);

/* ------------------------------------------------------------------ start-up */

#if MUI_USE_PAGES
struct mui_bundle;                      /* in `mui/mui_bundle.h` */

/* What `mui_rt_begin()` needs. Set `bundle` or `opened`, and leave out what you
 * don't use. The structure can go away after the call. What it points to must
 * stay valid. */
typedef struct {
    const void *bundle;                 /* The bytes of a bundle, in memory that the CPU can address. */
    const struct mui_bundle *opened;    /* Or a bundle in external storage, from `mui_bundle_open()`. */
    const char *start;                  /* The first page, which loads during the call. NULL for none. */

    const mui_rt_handler_entry_t *handlers;     /* As in `mui_rt_set_handlers()`. */
    uint8_t handler_count;
    uint8_t tag_count;
    const mui_rt_tag_t *const *tags;    /* Tags of your own, as in `mui_rt_register()`. */
    mui_rt_resolve_t resolve;           /* As in `mui_rt_set_resolver()`. It gets `user`. */
    mui_rt_log_t log;                   /* Says why something failed. */

    /* For the scripts of the bundle. The first four are for `board` functions and
     * `persist` variables, as in `mui_rt_sc_config_t`. */
    const mui_sc_board_t *const *boards;
    size_t board_count;
    bool (*load)(uint32_t key, void *data, uint32_t size, void *user);
    void (*save)(uint32_t key, const void *data, uint32_t size, void *user);
    mui_mem_t script;                   /* The memory of the scripts. Without it, they take what they need from your `alloc`. */
    uint32_t script_extra;              /* Bytes for arrays whose size is known only at run time. 0 is 256. */
    uint32_t step_limit;                /* Instructions for one call. 0 is 1,000,000. */
    void *user;                         /* For `resolve`, `load`, `save`, and `board` functions. */
} mui_rt_app_t;

/* Starts the runtime: opens the bundle, starts its scripts, and loads the first
 * page. Call it after `mui_begin()`. After that, `mui_tick()` runs the scripts, the
 * timers, and the page changes. Returns false, and tells the log why, if the bundle
 * is damaged, its scripts can't run on this firmware, or the first page doesn't load.
 * Call it again to start over. A member that you leave out keeps what an earlier
 * call set, such as the log. */
bool mui_rt_begin(const mui_rt_app_t *app);

/* Stops the scripts and the timers, unloads every document, and frees what the
 * runtime took. `mui_rt_begin()` and `mui_deinit()` do this for you. Call it from
 * the main loop. Don't call it, or `mui_deinit()`, from a `board` function: the script
 * that called the function is still running. */
void mui_rt_end(void);
#endif

/* ------------------------------------------------------------------- watching */

/* Called with an element that has changed. An engine installs a function here
 * to learn what its bindings must recompute. */
typedef void (*mui_rt_watch_t)(mui_obj_t *obj);

/* Sets the function that `mui_rt_watch()` and `mui_rt_changed()` call. Call it
 * from the main context. Pass NULL to remove it. */
void mui_rt_set_watch(mui_rt_watch_t fn);

/* Asks the runtime to call the watch function after `obj` sends
 * `MUI_EV_CHANGED`, which the user causes. The element's own `onchange` handler
 * runs first. The runtime keeps a few bytes for the element until its document
 * unloads. Returns false if the element isn't in a document, or if its callback
 * isn't the runtime's. Call it from the main context. */
bool mui_rt_watch(mui_obj_t *obj);

/* Tells the watch function that `obj` has changed. The library's setters, such
 * as `mui_slider_set()`, are quiet, so call this after your code sets a value
 * that a script binding reads. Pass NULL after code removes an element, or
 * changes a value in the script `store`: every binding then runs again, and a
 * binding whose element is gone is dropped. Call it from the main context. */
void mui_rt_changed(mui_obj_t *obj);

/* ------------------------------------------------------------------- scripts */

#if MUI_USE_SCRIPTS

/* A script engine runs the scripts of the pages. The bundle holds them,
 * compiled, so a compiled screen has no script text: the engine starts a page's
 * script when the page shows. The library's engine, for `muis`, is in
 * `mui_rt_sc.h`. */
typedef struct {
    /* Called before a document is unloaded. Drop everything that refers to it. */
    void (*unload)(void *user, mui_rt_doc_t *doc);
    /* Calls a function by name with no arguments. Optional. Timers need it. */
    bool (*call)(void *user, const char *function);
    /* Throws away all script state, so the next page starts clean. Optional. */
    void (*reset)(void *user);
    /* Called from `mui_tick()` with its milliseconds, after a page change.
     * Optional. An engine that watches values needs it. */
    void (*tick)(void *user, uint32_t ms);
    /* Called from `mui_rt_end()`: free your memory, and remove the engine. Optional. */
    void (*stop)(void *user);
} mui_rt_script_engine_t;

/* Installs the script engine. `mui_rt_sc_start()` calls this for you. Call it from
 * the main loop, before you load a document. */
void mui_rt_set_script_engine(const mui_rt_script_engine_t *engine, void *user);
#endif

/* ------------------------------------------------------- script services */

#if MUI_USE_SCRIPTS

/* Calls a function by name, with no arguments, in the script engine. Returns
 * false if there is no engine, or if the call fails. */
bool mui_rt_call_function(const char *name);

/* Resets the script engine, so that it forgets every variable and function.
 * Page changes call this. Do not call it while a script runs. */
void mui_rt_reset_scripts(void);

/* A function in C that scripts can call by name. It takes one string, and a
 * number converts to its text. It returns a number. Make each one a separate
 * const, so the linker removes the ones that you don't list. */
typedef struct {
    const char *name;
    int32_t (*fn)(const char *arg);
} mui_rt_native_t;

/* Sets the table of native functions. The table must stay valid. Call it from
 * the main loop, before you load a document. */
void mui_rt_set_natives(const mui_rt_native_t *const *natives, size_t count);
/* Returns false if no native has this name. */
bool mui_rt_call_native(const char *name, const char *arg, int32_t *result);
#if MUI_USE_TIMERS
/* Timers call a script function by name, because not every language has
 * closures. They run from `mui_tick()`. Start one from a script, or from C.
 * `mui_rt_timer_start()` returns an id above 0, or 0 if every slot is busy or
 * the name is too long. A one-shot timer frees its slot when it fires. */
int mui_rt_timer_start(uint32_t ms, bool repeat, const char *handler);
/* Stops the timer with this id. Returns false if there is no such timer. */
bool mui_rt_timer_cancel(int id);
/* Stops every timer. */
void mui_rt_timer_cancel_all(void);
#endif

#endif

/* -------------------------------------------------------------- templates */

/* A template is a screen with one element. You design it once, compile it as a
 * screen, and add copies of it. */
typedef struct {
    const char *name;
    const void *data;           /* the compiled screen */
    uint32_t size;
} mui_rt_template_t;

/* Sets the templates of a firmware that has no bundle. The list must stay valid.
 * A bundle's templates need no list. */
void mui_rt_set_templates(const mui_rt_template_t *templates, size_t count);

/* Adds a copy of the template `name` as the last child of `parent`, which is in
 * a loaded document. If `parent` is NULL, the copy goes into the `<mui>` element
 * of the current screen: the screen that is loading, else `mui_rt_page()`, else
 * the newest document. The template's `x`, `y`, and layout attributes place it.
 * Returns the copy, or NULL if there is no such template or screen, or memory
 * runs out. Part names are local to the copy. Remove it with
 * `mui_rt_remove_obj()`. Call it from the main context. */
mui_obj_t *mui_rt_add(mui_obj_t *parent, const char *name);

/* The element that has the `id` `name` in a copy, or NULL. */
mui_obj_t *mui_rt_part(const mui_obj_t *copy, const char *name);

/* The copy that `obj` is in, or is, or NULL. In a handler, use it on the object
 * to reach the other parts of the same copy. */
mui_obj_t *mui_rt_copy_of(const mui_obj_t *obj);

/* Returns true if `doc` is loaded and not yet unloaded. */
bool mui_rt_doc_live(const mui_rt_doc_t *doc);

/* Deletes an element and everything under it, and forgets their ids. It is
 * safe in an event handler. Returns false if there is no such element, or it
 * is a document's root. */
bool mui_rt_remove(const char *id);

/* Does what `mui_rt_remove()` does, for an element that you hold. */
bool mui_rt_remove_obj(mui_obj_t *obj);

/* Gives a list box, a roller, or a combo box its rows, as the text "a|b|c",
 * and copies them into the element's document, in place of the rows that an
 * earlier call set. Returns false for another widget, without memory, or if
 * `obj` isn't in a document. Call it from the main loop. */
bool mui_rt_set_items(mui_obj_t *obj, const char *items);

/* The `text` of a widget other than a label or a button. A tag whose widget has
 * text passes one of these, in static memory, to `mui_rt_use_text()` when it
 * creates the widget, so that a firmware that leaves the widget out doesn't link it.
 * Call it from the main loop. `next` starts as NULL and belongs to the library. */
typedef struct mui_rt_text {
    bool (*is)(const mui_obj_t *o);
    const char *(*get)(const mui_obj_t *o);
    void (*set)(mui_obj_t *o, const char *text);
    struct mui_rt_text *next;
} mui_rt_text_t;
void mui_rt_use_text(mui_rt_text_t *text);
/* For the `member` function of a tag whose widget has rows: when `name` is
 * "items" and `write` is true, call this with the widget's setter, and put the
 * result in `*value`. The rows live until the next call or the unload. */
bool mui_rt_take_items(mui_obj_t *obj, void (*set)(mui_obj_t *o, const char *const *items, uint16_t count));

/* Sets the function that runs for an event of an element, as `onclick`,
 * `onchange`, and `onsubmit` do for an element in a document. `ev` is
 * `MUI_EV_CLICKED`, `MUI_EV_CHANGED`, or `MUI_EV_SUBMIT`. The name is copied, and
 * it lives as long as the document. A call that changes the handler takes a few
 * bytes until the document unloads. NULL detaches, and takes none. Returns false
 * if `obj` isn't in a document. */
bool mui_rt_on(mui_obj_t *obj, mui_event_t ev, const char *function);

#if MUI_USE_PAGES
/* ------------------------------------------------------------------- pages */

/* Returns the compiled screen of a page by name, and its size in `*len`, or
 * NULL if you don't have it. It must stay valid until the page loads. */
typedef const void *(*mui_rt_page_t)(const char *name, size_t *len, void *user);
/* Sets the function that returns a page. Call it from the main loop, before you
 * call `mui_rt_navigate()`. */
void mui_rt_set_pages(mui_rt_page_t pages, void *user);

/* Sets the object that the pages load into. The default is `mui_screen()`. */
void mui_rt_set_page_parent(mui_obj_t *parent);

/* Asks to show a page. The change happens in the next `mui_tick()` or
 * `mui_rt_poll()`, so an event handler or a script can call this on its own
 * page. The old page unloads, its timers stop, and it goes on the back stack.
 * If the new page fails to load, the old one stays. Returns false if there is
 * no page source or the name is too long. */
bool mui_rt_navigate(const char *name);

/* Asks to return to the previous page. Returns false if there is none. */
bool mui_rt_back(void);

/* Applies a pending page change now. `mui_tick()` does this for you. */
void mui_rt_poll(void);

/* Returns the document of the page that shows now, or NULL. */
mui_rt_doc_t *mui_rt_page(void);
#endif

/* ----------------------------------------------------------------- documents */

/* Call the loaders from the main loop, and not from an event handler of an
 * element that the call unloads. */

/* Loads a compiled screen of `size` bytes, which a tool made with
 * `mui_bundle_compile_screen()` or `mui_screen`, from an asset in memory or in
 * external storage, into a new container under `parent`. In memory, it reads the
 * operations in place. In external storage, it reads one operation at a time
 * into a window of `MUI_MAX_WINDOW` bytes. Either way it allocates nothing but the
 * screen, and takes about `MUI_MAX_WINDOW` + 12 * `MUI_MAX_DEPTH` + 64 bytes of
 * stack. A screen that nests deeper than `MUI_MAX_DEPTH`, or needs a larger
 * window, fails with `MUI_RT_E_MEMORY`. Returns NULL on failure,
 * discards the partial document, and fills `error` if it isn't NULL. A screen of
 * another format, or damaged data, has the status `MUI_RT_E_READ`. Call it from
 * the main loop. */
mui_rt_doc_t *mui_rt_load_screen(mui_obj_t *parent, const mui_asset_t *asset, uint32_t size, mui_rt_error_t *error);

/* The container that holds the document's widgets. */
mui_obj_t *mui_rt_root(const mui_rt_doc_t *doc);

/* Returns the element with this `id`, or NULL. */
mui_obj_t *mui_rt_find(const mui_rt_doc_t *doc, const char *id);

/* Calls `fn` for every element that has an `id`, in the opposite order from the
 * document. The `id` string lives as long as the document. */
void mui_rt_each_id(const mui_rt_doc_t *doc, void (*fn)(const char *id, mui_obj_t *obj, void *user), void *user);

/* Widget properties by name, for script engines. The names are `x`, `y`, `w`,
 * `h`, `hidden`, `enabled`, `opacity`, `text`, `checked`, and `value`. Each
 * works for the widgets that have it. Call these from the main context. */
typedef enum { MUI_RT_PROP_NONE, MUI_RT_PROP_NUM, MUI_RT_PROP_STR } mui_rt_prop_t;

/* Reads a property into `*num` or `*str`, and returns which. A string stays
 * valid until the widget changes. Returns `MUI_RT_PROP_NONE` if the widget lacks it. */
mui_rt_prop_t mui_rt_prop_get(mui_obj_t *o, const char *name, int32_t *num, const char **str);
/* Writes a number, where booleans are 0 and 1. Returns false if the widget lacks it. */
bool mui_rt_prop_set_num(mui_obj_t *o, const char *name, int32_t value);
/* Asks the registered tags for a member. Used by the property functions. */
bool mui_rt_member(mui_obj_t *o, const char *name, bool write, int32_t *value);
/* Writes a string, which the widget copies. Returns false if the widget lacks it. */
bool mui_rt_prop_set_str(mui_obj_t *o, const char *name, const char *value);

#if MUI_USE_ANIM
/* Animates `x`, `y`, `w`, `h`, or `opacity` to a value over `ms` milliseconds.
 * `ease` is "linear", "in", "out", "inout", "overshoot", or "bounce", and NULL
 * means "out". Returns false for an unknown name or if the animator is full. */
bool mui_rt_prop_animate(mui_obj_t *o, const char *name, int32_t to, uint16_t ms, const char *ease);
#endif

/* Returns the element with this `id` from the newest loaded document that has
 * one, or NULL. */
mui_obj_t *mui_rt_find_any(const char *id);
/* Returns the `id` of an element, or NULL if it has none. The string lives as
 * long as its document. */
const char *mui_rt_id(const mui_obj_t *obj);

/* Deletes the document's widgets and frees what the runtime allocated for it. It
 * does nothing for a document that is already unloaded, or NULL.
 * Do not call it from one of the document's own event handlers. */
void mui_rt_unload(mui_rt_doc_t *doc);

#endif
