#include "mui/mui_rt_lang.h"

#if MUI_RT_LANG

#define N MUI_RT_LANG_NUMBER
#define T MUI_RT_LANG_TEXT
#define E MUI_RT_LANG_ELEMENT
#define F MUI_RT_LANG_NAME
#define X MUI_RT_LANG_ANY
#define V MUI_RT_LANG_NONE

static const mui_rt_lang_keyword_t keywords[] = {
    { "var", "Declares a variable: `var n = 0`.", 1 },
    { "array", "Declares an array: `array a[3] = 1, 2, 3`. `a[-1]` is the length.", 1 },
    { "func", "Declares a function: `func name(a, b) { ... }`.", 1 },
    { "return", "Leaves a function with a value. Without it, a function gives 0.", 1 },
    { "if", "Runs a block when the condition is not 0.", 1 },
    { "elseif", "Another condition after an `if`.", 1 },
    { "else", "The block that runs when no condition held.", 1 },
    { "while", "Repeats a block while the condition is not 0. It stops after a fixed number of laps.", 1 },
    { "print", "Adds numbers and strings to the text that `text()` returns.", 1 },
    { "bind", "Keeps a member equal to an expression, and runs it again when something that it reads changes: `bind bar.value = vol.value`.", 1 },
    { "on", "Attaches a handler to an event: `on toggle.change { ... }`.", 1 },
};

#define P0 { NULL, NULL, NULL, NULL }
static const mui_rt_lang_func_t functions[] = {
    { "get", "Reads a member of an element.", { "element", "member" }, { E, T }, 2, 2, X, 1 },
    { "set", "Writes a member of an element.", { "element", "member", "value" }, { E, T, X }, 3, 3, N, 1 },
    { "find", "Returns the element with an id, or 0 if there is none.", { "id" }, { T }, 1, 1, E, 1 },
    { "begin", "Starts a new text for `print` to fill.", P0, { 0 }, 0, 0, V, 1 },
    { "text", "Returns the text that `print` built since `begin()`.", P0, { 0 }, 0, 0, T, 1 },
    { "append", "Loads a markup fragment into the element with an id. Returns 1 if it worked.", { "parent_id", "text" }, { T, T }, 2, 2, N, 1 },
    { "remove", "Deletes an element.", { "element" }, { E }, 1, 1, V, 1 },
    { "call", "Calls a native function that the firmware registered.", { "name", "argument" }, { T, X }, 2, 2, N, 1 },
    { "log", "Writes a value to the log.", { "value" }, { X }, 1, 1, V, 1 },
    { "navigate", "Shows another page of the document.", { "page" }, { T }, 1, 1, V, 1 },
    { "back", "Returns to the page that came before.", P0, { 0 }, 0, 0, V, 1 },
    { "animate", "Moves a property to a value over a time. Returns 1 if it started.", { "element", "property", "to", "ms" }, { E, T, N, N }, 4, 4, N, 1 },
    { "after", "Runs a function once after a time. Returns a timer.", { "ms", "function" }, { N, F }, 2, 2, N, 1 },
    { "every", "Runs a function again and again. Returns a timer.", { "ms", "function" }, { N, F }, 2, 2, N, 1 },
    { "cancel", "Stops a timer.", { "timer" }, { N }, 1, 1, V, 1 },
};

static const mui_rt_lang_func_t methods[] = {
    { "show", "Shows the element.", P0, { 0 }, 0, 0, V, 1 },
    { "hide", "Hides the element.", P0, { 0 }, 0, 0, V, 1 },
    { "enable", "Lets the user use the element.", P0, { 0 }, 0, 0, V, 1 },
    { "disable", "Stops the user from using the element.", P0, { 0 }, 0, 0, V, 1 },
    { "remove", "Deletes the element.", P0, { 0 }, 0, 0, V, 1 },
    { "clear", "Deletes all the children of the element.", P0, { 0 }, 0, 0, V, 1 },
    { "add", "Fills a template, in which $1 to $9 are the arguments, and adds the result as a child. A static export fills no slot: put the changing part in a variable, and set it after the add.",
      { "template", "arg1", "arg2", "arg3" }, { T, X, X, X }, 4, 1, N, 1 },
    { "animate", "Moves a property to a value over a time, with an optional easing.",
      { "property", "to", "ms", "ease" }, { T, N, N, T }, 4, 3, N, 1 },
};

static const mui_rt_lang_event_t events[] = {
    { "click", "onclick", "CLICK", NULL, "The user pressed a button or a dialog's button." },
    { "change", "onchange", "CHANGE", NULL, "A value changed, or the user picked a tab." },
    { "submit", "onsubmit", "SUBMIT", NULL, "The user pressed Enter in a text field." },
    { "choice", "onchoice", NULL, "who.choice", "The user answered a dialog. `who.choice` is the button number, or -1 for Esc." },
};

size_t mui_rt_lang_keyword_count(void) { return sizeof keywords / sizeof keywords[0]; }
const mui_rt_lang_keyword_t *mui_rt_lang_keyword(size_t i) { return i < sizeof keywords / sizeof keywords[0] ? &keywords[i] : NULL; }
size_t mui_rt_lang_function_count(void) { return sizeof functions / sizeof functions[0]; }
const mui_rt_lang_func_t *mui_rt_lang_function(size_t i) { return i < sizeof functions / sizeof functions[0] ? &functions[i] : NULL; }
size_t mui_rt_lang_method_count(void) { return sizeof methods / sizeof methods[0]; }
const mui_rt_lang_func_t *mui_rt_lang_method(size_t i) { return i < sizeof methods / sizeof methods[0] ? &methods[i] : NULL; }
size_t mui_rt_lang_event_count(void) { return sizeof events / sizeof events[0]; }
const mui_rt_lang_event_t *mui_rt_lang_event(size_t i) { return i < sizeof events / sizeof events[0] ? &events[i] : NULL; }

#else
typedef int mui_rt_lang_unused_t;
#endif
