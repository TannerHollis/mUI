/* The runtime: it turns an XML document into a live widget tree, and serves it.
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
 * You choose what is in your product. Every tag is a `const mg_rt_tag_t`
 * that you pass to `mg_rt_register()`. A tag that you never mention is never
 * linked, so a firmware that serves only labels and buttons carries only
 * those. Link with section garbage collection to get this. */
#ifndef MG_RT_H
#define MG_RT_H

#include "mui/mg_xml.h"
#include "mui/mui.h"

typedef struct mg_rt_doc mg_rt_doc_t;

/* ------------------------------------------------------------------- config */

/* Set a switch to 0 to leave a feature out of the runtime. */
#ifndef MG_RT_IDS
#define MG_RT_IDS 1                 /* `id` attributes and `mg_rt_find()`. */
#endif
#ifndef MG_RT_PROPS_EXTRA
#define MG_RT_PROPS_EXTRA 1         /* Scripts read a button's `text`, a progress `value`, and `opacity`. Writing them always works. */
#endif
#ifndef MG_RT_XML
#define MG_RT_XML 1                 /* Loading XML text. 0 leaves out the parser, for firmware that loads only compiled screens. */
#endif
#ifndef MG_RT_BINARY
#define MG_RT_BINARY 1              /* `mg_rt_load_screen()`, which reads a compiled screen. */
#endif
#ifndef MG_RT_PACKED
#define MG_RT_PACKED 1              /* `mg_rt_load_packed()`, which reads a compressed document. */
#endif
#ifndef MG_RT_PACKED_WINDOW
#define MG_RT_PACKED_WINDOW 10      /* The largest window that it accepts, as a base-2 logarithm: 10 is 1 KB, and it is RAM while it loads. */
#endif
#ifndef MG_RT_PACKED_MAX
#define MG_RT_PACKED_MAX 262144u    /* The largest original document that it accepts, in bytes. */
#endif
#ifndef MG_RT_WATCH
#define MG_RT_WATCH 1               /* `mg_rt_watch()` and `mg_rt_changed()`, which script bindings use. Needs `MG_RT_HANDLERS`. */
#endif
#ifndef MG_RT_HANDLERS
#define MG_RT_HANDLERS 1            /* `onclick`, `onchange` and `onsubmit`. */
#endif
#ifndef MG_RT_STYLE_ATTRS
#define MG_RT_STYLE_ATTRS 1         /* `bg`, `color`, `radius`, `border`, `shadow`. Needs `MG_CFG_OBJ_STYLE`. */
#endif
#ifndef MG_RT_CLASSES
#define MG_RT_CLASSES 1             /* `<style>` rules and `class` attributes. Needs `MG_RT_STYLE_ATTRS`. */
#endif
#ifndef MG_RT_RULE_DECLS
#define MG_RT_RULE_DECLS 8          /* Declarations in one rule. */
#endif
#ifndef MG_RT_PERCENT
#define MG_RT_PERCENT 1             /* Sizes and positions such as `w="50%"`. */
#endif
#ifndef MG_RT_SCRIPTS
#define MG_RT_SCRIPTS 1             /* `<script>` elements and the script engine hook. */
#endif
#ifndef MG_RT_THEME
#define MG_RT_THEME 1               /* `theme` on `<mui>`, which sets the style of the display. */
#endif
#ifndef MG_RT_TIMERS
#define MG_RT_TIMERS 1              /* Script timers. Needs `MG_RT_SCRIPTS`. */
#endif
#ifndef MG_RT_GRID_TRACKS
#define MG_RT_GRID_TRACKS 16        /* Rows or columns in one `<grid>`. */
#endif
#ifndef MG_RT_PAGES
#define MG_RT_PAGES 1               /* Named pages, `mg_rt_navigate()`, and `mg_rt_back()`. */
#endif
#ifndef MG_RT_NAV_DEPTH
#define MG_RT_NAV_DEPTH 4           /* Pages that `mg_rt_back()` can return to. */
#endif
#ifndef MG_RT_PAGE_NAME
#define MG_RT_PAGE_NAME 24          /* The longest page name, with its NUL. */
#endif
#ifndef MG_RT_TIMER_MAX
#define MG_RT_TIMER_MAX 8           /* Timers that run at one time. */
#endif
#ifndef MG_RT_TIMER_NAME
#define MG_RT_TIMER_NAME 24         /* The longest handler name, with its NUL. */
#endif
#ifndef MG_RT_SCRIPT_MAX
#define MG_RT_SCRIPT_MAX 8192       /* The longest script, in bytes. */
#endif
#ifndef MG_RT_TEXT_MAX
#define MG_RT_TEXT_MAX 256          /* The longest text inside one element. */
#endif
#if !MG_RT_XML
#undef MG_RT_PACKED
#define MG_RT_PACKED 0              /* A packed document is XML text. */
#endif

/* ------------------------------------------------------------------ results */

typedef enum {
    MG_RT_OK,
    MG_RT_E_XML,                    /* The document isn't well-formed. See `mg_rt_error_t.xml`. */
    MG_RT_E_TAG,                    /* An element that no registered tag handles. */
    MG_RT_E_MEMORY,
    MG_RT_E_ATTR,                   /* A value that the tag can't use. */
    MG_RT_E_READ,                   /* Storage failed while loading. */
    MG_RT_E_SCRIPT                  /* A script failed. The document still loaded. */
} mg_rt_status_t;

typedef struct {
    mg_rt_status_t status;
    mg_xml_error_t xml;
    uint16_t line;
    char tag[24];                   /* The element involved, cut short if it is long. */
} mg_rt_error_t;

/* Returns a short description of an error, such as "bad attribute". The string
 * is constant. Call it from any context. */
const char *mg_rt_error_text(const mg_rt_error_t *error);

/* --------------------------------------------------------------------- tags */

typedef struct mg_rt_attrs {
    const mg_xml_attr_t *list;
    uint8_t count;
} mg_rt_attrs_t;

#define MG_RT_FIXED_W 1
#define MG_RT_FIXED_H 2

/* Returns an attribute's value, or NULL if it isn't there. */
const char *mg_rt_attr(const mg_rt_attrs_t *a, const char *name);
/* Returns an attribute as a number, or `fallback` if it is missing or isn't a
 * number. A number is kept between -32768 and 32767. */
int32_t mg_rt_attr_int(const mg_rt_attrs_t *a, const char *name, int32_t fallback);
/* Returns an attribute as a number, kept between `lo` and `hi`. A value outside
 * the range becomes the nearest end, without a log line, and a missing or bad
 * value is `fallback`. A tag uses it for an attribute that the widget stores in
 * a smaller type, so that 300 doesn't wrap to 44. */
int32_t mg_rt_attr_range(const mg_rt_attrs_t *a, const char *name, int32_t fallback, int32_t lo, int32_t hi);
/* Returns an attribute as a number from 0 to 255, with the rules of `mg_rt_attr_range()`. */
uint8_t mg_rt_attr_u8(const mg_rt_attrs_t *a, const char *name, int32_t fallback);
/* Returns an attribute as a boolean, or `fallback` if it is missing. A bare
 * attribute, "true", and "1" are true. */
bool mg_rt_attr_bool(const mg_rt_attrs_t *a, const char *name, bool fallback);
/* Reads "#rgb", "#rrggbb", or a name such as "red". */
mg_color_t mg_rt_attr_color(const mg_rt_attrs_t *a, const char *name, mg_color_t fallback);
/* Converts a value such as "#336699" to a color. Returns false if it can't. */
bool mg_rt_parse_color(const char *text, mg_color_t *out);

typedef struct {
    const char *name;
    /* Creates the widget. Return NULL to report `MG_RT_E_ATTR`. */
    mg_obj_t *(*create)(mg_obj_t *parent, const mg_rt_attrs_t *attrs);
    /* Optional. Gives the widget the text that is inside its element, with
     * runs of white space reduced to one space and the ends trimmed. `fixed`
     * has `MG_RT_FIXED_W` and `MG_RT_FIXED_H` set for each size that the
     * document gave, so the tag can size the rest to fit the text. */
    void (*text)(mg_obj_t *obj, const char *text, uint8_t fixed);
    /* Optional. Reads (`write` is false) or writes (`write` is true) a number
     * member that only this tag has, such as `selected`. Return true if the
     * object is yours and the member exists. Scripts reach it through
     * `mg_rt_prop_get()` and `mg_rt_prop_set_num()`. Keeping the member here
     * means a firmware that doesn't register the tag doesn't link the widget. */
    bool (*member)(mg_obj_t *obj, const char *name, bool write, int32_t *value);
} mg_rt_tag_t;

/* The tags that the library provides. Each exists only if its widget is
 * enabled with `MG_USE_*`. The root tag `mui` makes an invisible container
 * that fills its parent. */
extern const mg_rt_tag_t mg_rt_tag_mui, mg_rt_tag_panel, mg_rt_tag_label, mg_rt_tag_button,
    mg_rt_tag_checkbox, mg_rt_tag_toggle, mg_rt_tag_slider, mg_rt_tag_progress, mg_rt_tag_separator,
    mg_rt_tag_textfield, mg_rt_tag_image, mg_rt_tag_row, mg_rt_tag_column, mg_rt_tag_grid,
    mg_rt_tag_tabview, mg_rt_tag_tab, mg_rt_tag_keyboard, mg_rt_tag_dialog;

/* The root tag under its old name, `mgui`. Register it next to `mg_rt_tag_mui`
 * if your device loads documents that were written before the library was
 * renamed to mUI. A firmware that doesn't register it doesn't link it. */
extern const mg_rt_tag_t mg_rt_tag_mgui;

/* Makes every `<dialog>` open, so that a designer can draw it. A dialog that has
 * no `open` attribute is closed otherwise. Call it before `mg_rt_load()`. */
void mg_rt_set_preview(bool on);

/* Chooses the tags that documents may use. The table must stay valid. Call it
 * again to replace the table. You can put your own tags in it. */
void mg_rt_register(const mg_rt_tag_t *const *tags, uint8_t count);

/* ----------------------------------------------------------------- resources */

/* Looks up a font ('f') or an image ('i') by the name that a document uses,
 * as in `<image src="logo"/>`. Return NULL if you don't have it. */
typedef const void *(*mg_rt_resolve_t)(char kind, const char *name, void *user);
/* Sets the resolver. Call it before you load a document. Pass NULL to remove it. */
void mg_rt_set_resolver(mg_rt_resolve_t resolve, void *user);

/* Copies a string into memory that lives as long as the document. Use it in a
 * tag's `create` for any widget that keeps the pointer it is given, such as a
 * checkbox. Attribute values are only valid during the call. Returns NULL if
 * memory runs out, or if you call it outside `create`. */
const char *mg_rt_keep(const char *text);
/* Makes the document delete `obj` when it unloads. Use it in a tag's `create`
 * for a widget that lives outside the document's tree, such as a popup. It does
 * nothing for an object that is already gone. Returns false if memory runs out,
 * or if you call it outside `create`. */
bool mg_rt_own(mg_obj_t *obj);
/* Like `mg_rt_keep()`, for bytes, for example an array that a widget keeps. The
 * copy is aligned for any type. */
const void *mg_rt_keep_data(const void *data, size_t size);

/* Asks the resolver for a resource. Custom tags use it. Returns NULL if there
 * is no resolver or it has no such name. */
const void *mg_rt_resolve(char kind, const char *name);

/* ------------------------------------------------------------------ handlers */

#if MG_RT_HANDLERS
/* A handler runs when an element's event fires. `name` is the attribute's
 * value, for example "on_ok". */
typedef void (*mg_rt_handler_t)(mg_obj_t *obj, mg_event_t event, const char *name, void *user);

/* Receives every event of every element that names a handler. A script engine
 * installs itself here. */
void mg_rt_set_dispatch(mg_rt_handler_t dispatch, void *user);

typedef struct { const char *name; mg_event_cb_t cb; } mg_rt_handler_entry_t;

/* Installs a simple dispatcher that looks the name up in a table, and calls the
 * matching callback with `obj`, the event, and a NULL `user`. */
void mg_rt_set_handlers(const mg_rt_handler_entry_t *table, uint8_t count);
#endif

#if MG_RT_WATCH
/* ------------------------------------------------------------------- watching */

/* Called with an element that has changed. An engine installs a function here
 * to learn what its bindings must recompute. */
typedef void (*mg_rt_watch_t)(mg_obj_t *obj);

/* Sets the function that `mg_rt_watch()` and `mg_rt_changed()` call. Call it
 * from the main context. Pass NULL to remove it. */
void mg_rt_set_watch(mg_rt_watch_t fn);

/* Asks the runtime to call the watch function after `obj` sends
 * `MG_EV_CHANGED`, which the user causes. The element's own `onchange` handler
 * runs first. The runtime keeps a few bytes for the element until its document
 * unloads. Returns false if the element isn't in a document, or if its callback
 * isn't the runtime's. Call it from the main context. */
bool mg_rt_watch(mg_obj_t *obj);

/* Tells the watch function that `obj` has changed. The library's setters, such
 * as `mg_slider_set()`, are quiet, so call this after your code sets a value
 * that a script binding reads. Pass NULL after code removes an element, or
 * changes a value in the script `store`: every binding then runs again, and a
 * binding whose element is gone is dropped. Call it from the main context. */
void mg_rt_changed(mg_obj_t *obj);
#endif

/* ------------------------------------------------------------------- scripts */

#if MG_RT_SCRIPTS

/* A script engine runs the code in `<script type="...">` elements. The runtime
 * collects the scripts while it parses, and runs them in document order after
 * the whole document has loaded, so a script can use any element. Put code in a
 * CDATA section, so that `<` and `&` need no escapes. The engine that the
 * library provides is in `mg_rt_ts.h`. */
typedef struct {
    /* Runs one script. `type` is the element's `type` attribute, and is
     * "micropython" if the document leaves it out. Return false if it fails. */
    bool (*run)(void *user, const char *type, const char *source, mg_rt_doc_t *doc);
    /* Called before a document is unloaded. Drop everything that refers to it. */
    void (*unload)(void *user, mg_rt_doc_t *doc);
    /* Calls a function by name with no arguments. Optional. Timers need it. */
    bool (*call)(void *user, const char *function);
    /* Throws away all script state, so the next page starts clean. Optional. */
    void (*reset)(void *user);
    /* Called from `mg_rt_tick()` with the milliseconds since the last call.
     * Optional. An engine that watches values needs it. */
    void (*tick)(void *user, uint32_t ms);
} mg_rt_script_engine_t;

/* Installs the script engine. `mg_rt_ts_init()` calls this for you. Call it from
 * the main loop, before you load a document. */
void mg_rt_set_script_engine(const mg_rt_script_engine_t *engine, void *user);
#endif


/* ------------------------------------------------------- script services */

#if MG_RT_SCRIPTS

/* Calls a function by name, with no arguments, in the script engine. Returns
 * false if there is no engine, or if the call fails. */
bool mg_rt_call_function(const char *name);

/* Resets the script engine, so that it forgets every variable and function.
 * Page changes call this. Do not call it while a script runs. */
void mg_rt_reset_scripts(void);

/* Receives the text that scripts log, and the errors that they raise. Call it
 * with NULL to turn the log off. */
typedef void (*mg_rt_log_t)(const char *text);
/* Sets the log function. Call it from the main loop. */
void mg_rt_set_log(mg_rt_log_t log);
/* Sends a line to the log function, if there is one. Call it from the main loop. */
void mg_rt_log(const char *text);

/* A function in C that scripts can call by name. It takes one string, and a
 * number converts to its text. It returns a number. Make each one a separate
 * const, so the linker removes the ones that you don't list. */
typedef struct {
    const char *name;
    int32_t (*fn)(const char *arg);
} mg_rt_native_t;

/* Sets the table of native functions. The table must stay valid. Call it from
 * the main loop, before you load a document. */
void mg_rt_set_natives(const mg_rt_native_t *const *natives, size_t count);
/* Returns false if no native has this name. */
bool mg_rt_call_native(const char *name, const char *arg, int32_t *result);
#if MG_RT_TIMERS
/* Timers call a script function by name, because not every language has
 * closures. They run from `mg_rt_tick()`. Start one from a script, or from C.
 * `mg_rt_timer_start()` returns an id above 0, or 0 if every slot is busy or
 * the name is too long. A one-shot timer frees its slot when it fires. */
int mg_rt_timer_start(uint32_t ms, bool repeat, const char *handler);
/* Stops the timer with this id. Returns false if there is no such timer. */
bool mg_rt_timer_cancel(int id);
/* Stops every timer. */
void mg_rt_timer_cancel_all(void);

/* Advances the timers. `mg_rt_tick()` does this for you. */
void mg_rt_timers_run(uint32_t ms);          /* `mg_rt_tick()` calls this. */
#endif

#endif


/* -------------------------------------------------- changing a document */

#if MG_RT_XML
/* Parses an XML fragment and adds its elements as the last children of the
 * element `parent_id`. An empty `parent_id` means the root of the newest
 * document. The fragment can use any tag, attribute, class, and handler, but
 * not `<script>` or `<style>`. If the fragment fails, nothing is added, and
 * `error` says why. Returns false on failure.
 *
 * What an element needs for its style, handlers, and text stays with its
 * document until you unload it. An app that adds and removes elements all day
 * grows by a few dozen bytes each time, so reuse elements where you can. */
bool mg_rt_append(const char *parent_id, const char *xml, size_t len, mg_rt_error_t *error);

/* Does what `mg_rt_append()` does, for an element that you hold, whether or not
 * it has an `id`. */
bool mg_rt_append_to(mg_obj_t *parent, const char *xml, size_t len, mg_rt_error_t *error);
#endif

/* Returns true if `doc` is loaded and not yet unloaded. */
bool mg_rt_doc_live(const mg_rt_doc_t *doc);

/* Deletes an element and everything under it, and forgets their ids. It is
 * safe in an event handler. Returns false if there is no such element, or it
 * is a document's root. */
bool mg_rt_remove(const char *id);

/* Does what `mg_rt_remove()` does, for an element that you hold. */
bool mg_rt_remove_obj(mg_obj_t *obj);

#if MG_RT_HANDLERS
/* Sets the function that runs for an event of an element, as `onclick`,
 * `onchange`, and `onsubmit` do for an element in a document. `ev` is
 * `MG_EV_CLICKED`, `MG_EV_CHANGED`, or `MG_EV_SUBMIT`. The name is copied, and
 * it lives as long as the document. Each call takes a few bytes until the
 * document unloads. Returns false if `obj` isn't in a document. */
bool mg_rt_on(mg_obj_t *obj, mg_event_t ev, const char *function);
#endif

/* Call this once per loop with the milliseconds since the previous call, next
 * to `mg_tick()`. It runs the script timers, and then it applies a pending page
 * change. */
void mg_rt_tick(uint32_t ms);

#if MG_RT_PAGES
/* ------------------------------------------------------------------- pages */

#if MG_RT_XML
/* Returns the XML of a page by name, and its length in `*len`, or NULL if you
 * don't have it. The text must stay valid until the page loads. */
typedef const char *(*mg_rt_page_t)(const char *name, size_t *len, void *user);
/* Sets the function that returns the XML of a page. Call it from the main loop,
 * before you call `mg_rt_navigate()`. */
void mg_rt_set_pages(mg_rt_page_t pages, void *user);
#endif

/* Sets the object that the pages load into. The default is `mg_screen()`. */
void mg_rt_set_page_parent(mg_obj_t *parent);

/* Asks to show a page. The change happens in the next `mg_rt_tick()` or
 * `mg_rt_poll()`, so an event handler or a script can call this on its own
 * page. The old page unloads, its timers stop, and it goes on the back stack.
 * If the new page fails to load, the old one stays. Returns false if there is
 * no page source or the name is too long. */
bool mg_rt_navigate(const char *name);

/* Asks to return to the previous page. Returns false if there is none. */
bool mg_rt_back(void);

/* Applies a pending page change now. `mg_rt_tick()` calls this. */
void mg_rt_poll(void);

/* Returns the document of the page that shows now, or NULL. */
mg_rt_doc_t *mg_rt_page(void);
#endif

/* ----------------------------------------------------------------- documents */


/* Call the loaders from the main loop, and not from an event handler of an
 * element that the call unloads. */

#if MG_RT_XML
/* Loads a complete document from memory into a new container under `parent`.
 * Returns NULL on failure, and fills `error` if it isn't NULL. */
mg_rt_doc_t *mg_rt_load(mg_obj_t *parent, const char *xml, size_t len, mg_rt_error_t *error);

/* Loads a document as it arrives. Feed it any chunk size, and call
 * `mg_rt_end()` after the last chunk, which returns the document. The widgets
 * appear in the tree as their elements arrive, so they draw while a long page
 * is still coming in. `mg_rt_abort()` throws a partial document away. */
#endif
typedef struct mg_rt_load mg_rt_load_t;
/* Starts a load under `parent`. Returns NULL if memory runs out. */
mg_rt_load_t *mg_rt_begin(mg_obj_t *parent);
#if MG_RT_XML
/* Gives the parser the next chunk. Returns false if the document is wrong, and
 * then you call `mg_rt_end()` to get the error. */
bool mg_rt_feed(mg_rt_load_t *load, const char *data, size_t len);
#endif
/* Finishes the load. Returns the document, or NULL on failure, with `error`
 * filled in if it isn't NULL. It frees `load`. */
mg_rt_doc_t *mg_rt_end(mg_rt_load_t *load, mg_rt_error_t *error);
/* Stops a load and removes the widgets that it made. It frees `load`. */
void mg_rt_abort(mg_rt_load_t *load);
/* Call all four functions from the main loop. */

#if MG_RT_XML
/* Loads a document of `size` bytes from an asset, in memory or in external
 * storage, in pieces that fit in a small buffer. */
mg_rt_doc_t *mg_rt_load_asset(mg_obj_t *parent, const mg_asset_t *asset, uint32_t size,
                              mg_rt_error_t *error);
#endif

#if MG_RT_BINARY
/* Loads a compiled screen of `size` bytes, which a tool made with
 * `mg_bundle_compile_screen()`, from an asset in memory or in external
 * storage. It reads one element at a time, with no XML parser, and builds the
 * same widgets as the XML would. If the data is damaged, it discards the
 * partial document, and `error` has the status `MG_RT_E_READ`. Call it from the
 * main loop. */
mg_rt_doc_t *mg_rt_load_screen(mg_obj_t *parent, const mg_asset_t *asset, uint32_t size, mg_rt_error_t *error);
#endif

#if MG_RT_PACKED
/* Loads a packed document, which a tool made with `mg_rt_pack()`, from an asset
 * of `size` bytes in memory or in external storage. See
 * `docs/COMPRESSED_DOCUMENTS.md`. A document that doesn't start with the packed
 * magic loads as plain XML. The function decodes 32 bytes at a time and feeds
 * the parser, and it takes a window of up to `1 << MG_RT_PACKED_WINDOW` bytes
 * from the heap until it returns. If the data is damaged, it discards the
 * partial document, and `error` has the status `MG_RT_E_READ`. Call it from the
 * main loop, because it waits for external storage. */
mg_rt_doc_t *mg_rt_load_packed(mg_obj_t *parent, const mg_asset_t *asset, uint32_t size, mg_rt_error_t *error);
#endif

/* The container that holds the document's widgets. */
mg_obj_t *mg_rt_root(const mg_rt_doc_t *doc);

#if MG_RT_IDS
/* Returns the element with this `id`, or NULL. */
mg_obj_t *mg_rt_find(const mg_rt_doc_t *doc, const char *id);

/* Calls `fn` for every element that has an `id`, in the opposite order from the
 * document. The `id` string lives as long as the document. */
void mg_rt_each_id(const mg_rt_doc_t *doc, void (*fn)(const char *id, mg_obj_t *obj, void *user), void *user);
#endif


/* Widget properties by name, for script engines. The names are `x`, `y`, `w`,
 * `h`, `hidden`, `enabled`, `opacity`, `text`, `checked`, and `value`. Each
 * works for the widgets that have it. Call these from the main context. */
typedef enum { MG_RT_PROP_NONE, MG_RT_PROP_NUM, MG_RT_PROP_STR } mg_rt_prop_t;

/* Reads a property into `*num` or `*str`, and returns which. A string stays
 * valid until the widget changes. Returns `MG_RT_PROP_NONE` if the widget lacks it. */
mg_rt_prop_t mg_rt_prop_get(mg_obj_t *o, const char *name, int32_t *num, const char **str);
/* Writes a number, where booleans are 0 and 1. Returns false if the widget lacks it. */
bool mg_rt_prop_set_num(mg_obj_t *o, const char *name, int32_t value);
/* Asks the registered tags for a member. Used by the property functions. */
bool mg_rt_member(mg_obj_t *o, const char *name, bool write, int32_t *value);
/* Writes a string, which the widget copies. Returns false if the widget lacks it. */
bool mg_rt_prop_set_str(mg_obj_t *o, const char *name, const char *value);

#if MG_CFG_ANIM
/* Animates `x`, `y`, `w`, `h`, or `opacity` to a value over `ms` milliseconds.
 * `ease` is "linear", "in", "out", "inout", "overshoot", or "bounce", and NULL
 * means "out". Returns false for an unknown name or if the animator is full. */
bool mg_rt_prop_animate(mg_obj_t *o, const char *name, int32_t to, uint16_t ms, const char *ease);
#endif

/* Returns the element with this `id` from the newest loaded document that has
 * one, or NULL. */
mg_obj_t *mg_rt_find_any(const char *id);
/* Returns the `id` of an element, or NULL if it has none. The string lives as
 * long as its document. */
const char *mg_rt_id(const mg_obj_t *obj);

/* Deletes the document's widgets and frees what the runtime allocated for it.
 * Do not call it from one of the document's own event handlers. */
void mg_rt_unload(mg_rt_doc_t *doc);

#endif
