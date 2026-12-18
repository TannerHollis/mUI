/* The runtime: it turns a compiled screen into a live widget tree, and serves it.
 *
 * The document is the application. Its elements are widgets, its attributes
 * are properties, and `onclick="name"` attributes connect events to handlers
 * that you register, or, with a script engine, to functions in the document.
 *
 *   <mui>
 *     <label id="title" x="10" y="8" color="#336699">Hello</label>
 *     <button id="ok" x="10" y="40" w="80" h="28" onclick="on_ok">OK</button>
 *   </mui>
 *
 * You choose what is in your product. Every tag is a `const mui_rt_tag_t`
 * that you pass to `mui_rt_register()`. A tag that you never mention is never
 * linked, so a firmware that serves only labels and buttons carries only
 * those. Link with section garbage collection to get this. */
#ifndef MUI_RT_H
#define MUI_RT_H

#include "mui/mui_xml.h"
#include "mui/mui.h"

typedef struct mui_rt_doc mui_rt_doc_t;

/* ------------------------------------------------------------------- config */

/* Set a switch to 0 to leave a feature out of the runtime. */
#ifndef MUI_RT_IDS
#define MUI_RT_IDS 1                /* `id` attributes and `mui_rt_find()`. */
#endif
#ifndef MUI_RT_PROPS_EXTRA
#define MUI_RT_PROPS_EXTRA 1        /* Scripts read a button's `text`, a progress `value`, and `opacity`. Writing them always works. */
#endif
#ifndef MUI_RT_WATCH
#define MUI_RT_WATCH 1              /* `mui_rt_watch()` and `mui_rt_changed()`, which script bindings use. Needs `MUI_RT_HANDLERS`. */
#endif
#ifndef MUI_RT_HANDLERS
#define MUI_RT_HANDLERS 1           /* `onclick`, `onchange` and `onsubmit`. */
#endif
#ifndef MUI_RT_STYLE_ATTRS
#define MUI_RT_STYLE_ATTRS 1        /* `bg`, `color`, `radius`, `border`, `shadow`. Needs `MUI_CFG_OBJ_STYLE`. */
#endif
#ifndef MUI_RT_CLASSES
#define MUI_RT_CLASSES 1            /* `<style>` rules and `class` attributes. Needs `MUI_RT_STYLE_ATTRS`. */
#endif
#ifndef MUI_RT_RULE_DECLS
#define MUI_RT_RULE_DECLS 8         /* Declarations in one rule. */
#endif
#ifndef MUI_RT_PERCENT
#define MUI_RT_PERCENT 1            /* Sizes and positions such as `w="50%"`. */
#endif
#ifndef MUI_RT_SCRIPTS
#define MUI_RT_SCRIPTS 1            /* `<script>` elements and the script engine hook. */
#endif
#ifndef MUI_RT_THEME
#define MUI_RT_THEME 1              /* `theme` on `<mui>`, which sets the style of the display. */
#endif
#ifndef MUI_RT_ITEMS_MAX
#define MUI_RT_ITEMS_MAX 32         /* The items of one `listbox`, `combobox`, or `roller`. It is stack while the list loads. */
#endif
#ifndef MUI_RT_TIMERS
#define MUI_RT_TIMERS 1             /* Script timers. Needs `MUI_RT_SCRIPTS`. */
#endif
#ifndef MUI_RT_GRID_TRACKS
#define MUI_RT_GRID_TRACKS 16       /* Rows or columns in one `<grid>`. */
#endif
#ifndef MUI_RT_PAGES
#define MUI_RT_PAGES 1              /* Named pages, `mui_rt_navigate()`, and `mui_rt_back()`. */
#endif
#ifndef MUI_RT_NAV_DEPTH
#define MUI_RT_NAV_DEPTH 4          /* Pages that `mui_rt_back()` can return to. */
#endif
#ifndef MUI_RT_PAGE_NAME
#define MUI_RT_PAGE_NAME 24         /* The longest page name, with its NUL. */
#endif
#ifndef MUI_RT_TIMER_MAX
#define MUI_RT_TIMER_MAX 8          /* Timers that run at one time. */
#endif
#ifndef MUI_RT_TIMER_NAME
#define MUI_RT_TIMER_NAME 24        /* The longest handler name, with its NUL. */
#endif
#ifndef MUI_RT_SCRIPT_MAX
#define MUI_RT_SCRIPT_MAX 8192      /* The longest script, in bytes. */
#endif
#ifndef MUI_RT_TEXT_MAX
#define MUI_RT_TEXT_MAX 256         /* The longest text inside one element. */
#endif
/* ------------------------------------------------------------ dependencies
 * A switch that needs another fails the build here, with the reason, and not
 * later with a missing symbol. */
#if MUI_USE_COMBOBOX && !MUI_USE_LISTBOX
#error "MUI_USE_COMBOBOX needs MUI_USE_LISTBOX"
#endif
#if MUI_RT_WATCH && !MUI_RT_HANDLERS
#error "MUI_RT_WATCH needs MUI_RT_HANDLERS"
#endif
#if MUI_RT_STYLE_ATTRS && !MUI_CFG_OBJ_STYLE
#error "MUI_RT_STYLE_ATTRS needs MUI_CFG_OBJ_STYLE: define MUI_RT_STYLE_ATTRS as 0 too"
#endif
#if MUI_RT_CLASSES && !MUI_RT_STYLE_ATTRS
#error "MUI_RT_CLASSES needs MUI_RT_STYLE_ATTRS"
#endif
#if MUI_RT_TIMERS && !MUI_RT_SCRIPTS
#error "MUI_RT_TIMERS needs MUI_RT_SCRIPTS"
#endif

/* ------------------------------------------------------------------ results */

typedef enum {
    MUI_RT_OK,
    MUI_RT_E_TAG,                   /* An element that no registered tag handles. */
    MUI_RT_E_MEMORY,
    MUI_RT_E_ATTR,                  /* A value that the tag can't use. */
    MUI_RT_E_READ,                  /* Storage failed while loading. */
    MUI_RT_E_SCRIPT,                /* A script failed. The document still loaded. */
    MUI_RT_E_FEATURE                /* The screen needs a feature that this firmware leaves out: `error.tag` names its switch. */
} mui_rt_status_t;

typedef struct {
    mui_rt_status_t status;
    uint16_t line;
    char tag[24];                   /* The element involved, cut short if it is long. */
} mui_rt_error_t;

/* Returns a short description of an error, such as "bad attribute". The string
 * is constant. Call it from any context. */
const char *mui_rt_error_text(const mui_rt_error_t *error);

/* --------------------------------------------------------------------- tags */

typedef struct mui_rt_attrs {
    const mui_xml_attr_t *list;
    uint8_t count;
} mui_rt_attrs_t;

#define MUI_RT_FIXED_W 1
#define MUI_RT_FIXED_H 2

/* Returns an attribute's value, or NULL if it isn't there. */
const char *mui_rt_attr(const mui_rt_attrs_t *a, const char *name);
/* Returns an attribute as a number, or `fallback` if it is missing or isn't a
 * number. A number is kept between -32768 and 32767. */
int32_t mui_rt_attr_int(const mui_rt_attrs_t *a, const char *name, int32_t fallback);
/* Returns an attribute as a number, kept between `lo` and `hi`. A value outside
 * the range becomes the nearest end, without a log line, and a missing or bad
 * value is `fallback`. A tag uses it for an attribute that the widget stores in
 * a smaller type, so that 300 doesn't wrap to 44. */
int32_t mui_rt_attr_range(const mui_rt_attrs_t *a, const char *name, int32_t fallback, int32_t lo, int32_t hi);
/* Returns an attribute as a number from 0 to 255, with the rules of `mui_rt_attr_range()`. */
uint8_t mui_rt_attr_u8(const mui_rt_attrs_t *a, const char *name, int32_t fallback);
/* Returns an attribute as a boolean, or `fallback` if it is missing. A bare
 * attribute, "true", and "1" are true. */
bool mui_rt_attr_bool(const mui_rt_attrs_t *a, const char *name, bool fallback);
/* Reads "#rgb", "#rrggbb", or a name such as "red". */
mui_color_t mui_rt_attr_color(const mui_rt_attrs_t *a, const char *name, mui_color_t fallback);
/* Converts a value such as "#336699" to a color. Returns false if it can't. */
bool mui_rt_parse_color(const char *text, mui_color_t *out);

typedef struct {
    const char *name;
    /* Creates the widget. Return NULL to report `MUI_RT_E_ATTR`. */
    mui_obj_t *(*create)(mui_obj_t *parent, const mui_rt_attrs_t *attrs);
    /* Optional. Gives the widget the text that is inside its element, with
     * runs of white space reduced to one space and the ends trimmed. `fixed`
     * has `MUI_RT_FIXED_W` and `MUI_RT_FIXED_H` set for each size that the
     * document gave, so the tag can size the rest to fit the text. */
    void (*text)(mui_obj_t *obj, const char *text, uint8_t fixed);
    /* Optional. Reads (`write` is false) or writes (`write` is true) a number
     * member that only this tag has, such as `selected`. Return true if the
     * object is yours and the member exists. Scripts reach it through
     * `mui_rt_prop_get()` and `mui_rt_prop_set_num()`. Keeping the member here
     * means a firmware that doesn't register the tag doesn't link the widget.
     * A tag of your own that creates a checkbox, toggle, slider, or progress bar
     * sets this to the built-in tag's function, or has you register that tag. */
    bool (*member)(mui_obj_t *obj, const char *name, bool write, int32_t *value);
    /* Optional, for a container. Called for every element that loads, with
     * the element's attributes: if `child->parent` is this tag's widget, place
     * the child, for example from a flex item's `grow` or a grid cell's `row`.
     * Keeping it here means a firmware that doesn't register the container
     * doesn't link it. */
    void (*place)(mui_obj_t *child, const mui_rt_attrs_t *attrs);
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

/* The root tag under its old name, `mgui`. Register it next to `mui_rt_tag_mui`
 * if your device loads documents that were written before the library was
 * renamed to mUI. A firmware that doesn't register it doesn't link it. */
extern const mui_rt_tag_t mui_rt_tag_mgui;

/* Makes every `<dialog>` open, so that a designer can draw it. A dialog that has
 * no `open` attribute is closed otherwise. Call it before you load a screen. */
void mui_rt_set_preview(bool on);

/* Chooses the tags that documents may use. The table must stay valid. Call it
 * again to replace the table. You can put your own tags in it. */
void mui_rt_register(const mui_rt_tag_t *const *tags, uint8_t count);

/* ----------------------------------------------------------------- resources */

/* Looks up a font ('f') or an image ('i') by the name that a document uses,
 * as in `<image src="logo"/>`. Return NULL if you don't have it. */
typedef const void *(*mui_rt_resolve_t)(char kind, const char *name, void *user);
/* Sets the resolver. Call it before you load a document. Pass NULL to remove it. */
void mui_rt_set_resolver(mui_rt_resolve_t resolve, void *user);

/* Copies a string into memory that lives as long as the document. Use it in a
 * tag's `create` for any widget that keeps the pointer it is given, such as a
 * checkbox. Attribute values are only valid during the call. Returns NULL if
 * memory runs out, or if you call it outside `create`. */
const char *mui_rt_keep(const char *text);
/* Makes the document delete `obj` when it unloads. Use it in a tag's `create`
 * for a widget that lives outside the document's tree, such as a popup. It does
 * nothing for an object that is already gone. Returns false if memory runs out,
 * or if you call it outside `create`. */
bool mui_rt_own(mui_obj_t *obj);
/* Like `mui_rt_keep()`, for bytes, for example an array that a widget keeps. The
 * copy is aligned for any type. */
const void *mui_rt_keep_data(const void *data, size_t size);

/* Asks the resolver for a resource. Custom tags use it. Returns NULL if there
 * is no resolver or it has no such name. */
const void *mui_rt_resolve(char kind, const char *name);

/* ------------------------------------------------------------------ handlers */

#if MUI_RT_HANDLERS
/* A handler runs when an element's event fires. `name` is the attribute's
 * value, for example "on_ok". */
typedef void (*mui_rt_handler_t)(mui_obj_t *obj, mui_event_t event, const char *name, void *user);

/* Receives every event of every element that names a handler. A script engine
 * installs itself here. */
void mui_rt_set_dispatch(mui_rt_handler_t dispatch, void *user);

typedef struct { const char *name; mui_event_cb_t cb; } mui_rt_handler_entry_t;

/* Installs a simple dispatcher that looks the name up in a table, and calls the
 * matching callback with `obj`, the event, and a NULL `user`. */
void mui_rt_set_handlers(const mui_rt_handler_entry_t *table, uint8_t count);
#endif

#if MUI_RT_WATCH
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
#endif

/* ------------------------------------------------------------------- scripts */

#if MUI_RT_SCRIPTS

/* A script engine runs the `<script type="...">` elements of a screen, in
 * document order, after the whole screen has loaded, so a script can use any
 * element. The bundle holds the compiled scripts, so the runtime passes only
 * each script's type: it doesn't copy the source text. The library's engine,
 * for `muis`, is in `mui_rt_sc.h`. */
typedef struct {
    /* Runs one script. `type` is the element's `type` attribute, and is
     * "muis" if the document leaves it out. `source` is empty. Return false
     * if it fails. */
    bool (*run)(void *user, const char *type, const char *source, mui_rt_doc_t *doc);
    /* Called before a document is unloaded. Drop everything that refers to it. */
    void (*unload)(void *user, mui_rt_doc_t *doc);
    /* Calls a function by name with no arguments. Optional. Timers need it. */
    bool (*call)(void *user, const char *function);
    /* Throws away all script state, so the next page starts clean. Optional. */
    void (*reset)(void *user);
    /* Called from `mui_rt_tick()` with the milliseconds since the last call.
     * Optional. An engine that watches values needs it. */
    void (*tick)(void *user, uint32_t ms);
} mui_rt_script_engine_t;

/* Installs the script engine. `mui_rt_sc_start()` calls this for you. Call it from
 * the main loop, before you load a document. */
void mui_rt_set_script_engine(const mui_rt_script_engine_t *engine, void *user);
#endif


/* ------------------------------------------------------- script services */

#if MUI_RT_SCRIPTS

/* Calls a function by name, with no arguments, in the script engine. Returns
 * false if there is no engine, or if the call fails. */
bool mui_rt_call_function(const char *name);

/* Resets the script engine, so that it forgets every variable and function.
 * Page changes call this. Do not call it while a script runs. */
void mui_rt_reset_scripts(void);

/* Receives the text that scripts log, and the errors that they raise. Call it
 * with NULL to turn the log off. */
typedef void (*mui_rt_log_t)(const char *text);
/* Sets the log function. Call it from the main loop. */
void mui_rt_set_log(mui_rt_log_t log);
/* Sends a line to the log function, if there is one. Call it from the main loop. */
void mui_rt_log(const char *text);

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
#if MUI_RT_TIMERS
/* Timers call a script function by name, because not every language has
 * closures. They run from `mui_rt_tick()`. Start one from a script, or from C.
 * `mui_rt_timer_start()` returns an id above 0, or 0 if every slot is busy or
 * the name is too long. A one-shot timer frees its slot when it fires. */
int mui_rt_timer_start(uint32_t ms, bool repeat, const char *handler);
/* Stops the timer with this id. Returns false if there is no such timer. */
bool mui_rt_timer_cancel(int id);
/* Stops every timer. */
void mui_rt_timer_cancel_all(void);

/* Advances the timers. `mui_rt_tick()` does this for you. */
void mui_rt_timers_run(uint32_t ms);         /* `mui_rt_tick()` calls this. */
#endif

#endif

#if MUI_RT_IDS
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

/* For `mui_rt_set_bundle()`. */
void mui_rt_set_template_source(bool (*source)(const char *, mui_asset_t *, uint32_t *));
#endif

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
 * creates the widget, so that only a firmware that registers the tag links it.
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

#if MUI_RT_HANDLERS
/* Sets the function that runs for an event of an element, as `onclick`,
 * `onchange`, and `onsubmit` do for an element in a document. `ev` is
 * `MUI_EV_CLICKED`, `MUI_EV_CHANGED`, or `MUI_EV_SUBMIT`. The name is copied, and
 * it lives as long as the document. A call that changes the handler takes a few
 * bytes until the document unloads. NULL detaches, and takes none. Returns false
 * if `obj` isn't in a document. */
bool mui_rt_on(mui_obj_t *obj, mui_event_t ev, const char *function);
#endif

/* Call this once per loop with the milliseconds since the previous call, next
 * to `mui_tick()`. It runs the script timers, and then it applies a pending page
 * change. */
void mui_rt_tick(uint32_t ms);

#if MUI_RT_PAGES
/* ------------------------------------------------------------------- pages */

/* Returns the compiled screen of a page by name, and its size in `*len`, or
 * NULL if you don't have it. It must stay valid until the page loads. */
typedef const void *(*mui_rt_page_t)(const char *name, size_t *len, void *user);
/* Sets the function that returns a page. Call it from the main loop, before you
 * call `mui_rt_navigate()`. */
void mui_rt_set_pages(mui_rt_page_t pages, void *user);

/* Sets the object that the pages load into. The default is `mui_screen()`. */
void mui_rt_set_page_parent(mui_obj_t *parent);

/* Asks to show a page. The change happens in the next `mui_rt_tick()` or
 * `mui_rt_poll()`, so an event handler or a script can call this on its own
 * page. The old page unloads, its timers stop, and it goes on the back stack.
 * If the new page fails to load, the old one stays. Returns false if there is
 * no page source or the name is too long. */
bool mui_rt_navigate(const char *name);

/* Asks to return to the previous page. Returns false if there is none. */
bool mui_rt_back(void);

/* Applies a pending page change now. `mui_rt_tick()` calls this. */
void mui_rt_poll(void);

/* Returns the document of the page that shows now, or NULL. */
mui_rt_doc_t *mui_rt_page(void);
#endif

/* ----------------------------------------------------------------- documents */


/* Call the loaders from the main loop, and not from an event handler of an
 * element that the call unloads. */

/* Loads a compiled screen of `size` bytes, which a tool made with
 * `mui_bundle_compile_screen()` or `mui_screen`, from an asset in memory or in
 * external storage, into a new container under `parent`. It reads one element at
 * a time. Returns NULL on failure, and fills `error` if it isn't NULL. If the
 * data is damaged, it discards the partial document, and `error` has the status
 * `MUI_RT_E_READ`. Call it from the main loop. */
mui_rt_doc_t *mui_rt_load_screen(mui_obj_t *parent, const mui_asset_t *asset, uint32_t size, mui_rt_error_t *error);

/* The container that holds the document's widgets. */
mui_obj_t *mui_rt_root(const mui_rt_doc_t *doc);

#if MUI_RT_IDS
/* Returns the element with this `id`, or NULL. */
mui_obj_t *mui_rt_find(const mui_rt_doc_t *doc, const char *id);

/* Calls `fn` for every element that has an `id`, in the opposite order from the
 * document. The `id` string lives as long as the document. */
void mui_rt_each_id(const mui_rt_doc_t *doc, void (*fn)(const char *id, mui_obj_t *obj, void *user), void *user);
#endif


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

#if MUI_CFG_ANIM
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

/* Deletes the document's widgets and frees what the runtime allocated for it.
 * Do not call it from one of the document's own event handlers. */
void mui_rt_unload(mui_rt_doc_t *doc);

#endif
