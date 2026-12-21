/* SPDX-License-Identifier: Apache-2.0 */
#include "mui/mui_rt_lang.h"

#if MUI_RT_LANG

#define N MUI_RT_LANG_NUMBER
#define T MUI_RT_LANG_TEXT
#define E MUI_RT_LANG_ELEMENT
#define F MUI_RT_LANG_NAME
#define X MUI_RT_LANG_ANY
#define V MUI_RT_LANG_NONE

static const mui_rt_lang_keyword_t keywords[] = {
    { "void", "The type of a function that returns nothing.", 1 },
    { "int", "A 32-bit whole number.", 1 },
    { "float", "A 32-bit number with a fraction.", 1 },
    { "bool", "`true` or `false`.", 1 },
    { "char", "A character. A `char` array holds text.", 1 },
    { "element", "An element of the screen.", 1 },
    { "struct", "Groups variables under one type.", 1 },
    { "static", "A variable that keeps its value while the program runs.", 1 },
    { "persist", "A `static` variable that also survives power-off.", 1 },
    { "const", "A value that can't change.", 1 },
    { "bind", "Keeps a member equal to an expression: `bind bar->value = level->value;`.", 1 },
    { "board", "Declares a function that the firmware provides.", 1 },
    { "if", "Runs a block when the condition is true.", 1 },
    { "else", "The block that runs when the condition is false.", 1 },
    { "switch", "Chooses a `case` by value.", 1 },
    { "case", "A value of a `switch`.", 1 },
    { "default", "The `case` for every other value.", 1 },
    { "while", "Repeats a block while the condition is true.", 1 },
    { "for", "A loop with a start, a condition, and a step.", 1 },
    { "do", "A loop that runs its block at least once.", 1 },
    { "break", "Leaves a loop or a `switch`.", 1 },
    { "continue", "Starts the next lap of a loop.", 1 },
    { "return", "Leaves a function, with a value.", 1 },
    { "true", "The true value.", 1 },
    { "false", "The false value.", 1 },
    { "NULL", "No element.", 1 },
};

#define P0 { NULL, NULL, NULL, NULL }
static const mui_rt_lang_func_t functions[] = {
    { "millis", "Milliseconds since the scripts started.", P0, { 0 }, 0, 0, N, 1 },
    { "template", "Makes a copy of a template, or returns `NULL`. Without a parent, the copy goes into the current screen.", { "name", "parent" }, { T, E }, 2, 1, E, 1 },
    { "find", "Returns the element with an id, or `NULL`.", { "id" }, { T }, 1, 1, E, 1 },
    { "event_source", "Returns the element where the click or change started, or `NULL`.", P0, { 0 }, 0, 0, E, 1 },
    { "event_stop", "Keeps the current click from going to the parents.", P0, { 0 }, 0, 0, V, 1 },
    { "after", "Runs a function once after a time. Returns a timer.", { "ms", "function" }, { N, F }, 2, 2, N, 1 },
    { "every", "Runs a function again and again. Returns a timer.", { "ms", "function" }, { N, F }, 2, 2, N, 1 },
    { "cancel", "Stops a timer. Returns `true` if it was running.", { "timer" }, { N }, 1, 1, N, 1 },
    { "navigate", "Shows another screen after the handler returns.", { "name" }, { T }, 1, 1, N, 1 },
    { "back", "Returns to the screen that came before.", P0, { 0 }, 0, 0, N, 1 },
    { "print", "Writes a value to the log.", { "value" }, { X }, 1, 1, V, 1 },
    { "format", "Writes text into a `char` array: `format(text, \"%d\", n)`.", { "dst", "format", "value" }, { T, T, X }, 3, 2, V, 1 },
    { "len", "The number of items in an array.", { "array" }, { X }, 1, 1, N, 1 },
    { "strlen", "The length of a text.", { "text" }, { T }, 1, 1, N, 1 },
    { "strcmp", "Compares two texts. 0 means that they are equal.", { "a", "b" }, { T, T }, 2, 2, N, 1 },
    { "strcpy", "Copies a text into a `char` array.", { "dst", "src" }, { T, T }, 2, 2, V, 1 },
    { "strcat", "Adds a text to the end of a `char` array.", { "dst", "src" }, { T, T }, 2, 2, V, 1 },
    { "parse_int", "Reads a whole number from a text.", { "text" }, { T }, 1, 1, N, 1 },
    { "asset", "Returns the handle of an asset of the bundle.", { "name" }, { T }, 1, 1, N, 1 },
    { "asset_size", "The size of an asset, in bytes.", { "asset" }, { N }, 1, 1, N, 1 },
    { "asset_read", "Reads bytes of an asset into an array.", { "asset", "offset", "array" }, { N, N, X }, 3, 3, N, 1 },
    { "asset_text", "Reads text of an asset into a `char` array.", { "asset", "offset", "dst" }, { N, N, T }, 3, 3, N, 1 },
    { "asset_u8", "Reads an unsigned byte of an asset.", { "asset", "offset" }, { N, N }, 2, 2, N, 1 },
    { "asset_i8", "Reads a signed byte of an asset.", { "asset", "offset" }, { N, N }, 2, 2, N, 1 },
    { "asset_u16", "Reads an unsigned 16-bit number of an asset.", { "asset", "offset" }, { N, N }, 2, 2, N, 1 },
    { "asset_i16", "Reads a signed 16-bit number of an asset.", { "asset", "offset" }, { N, N }, 2, 2, N, 1 },
    { "asset_i32", "Reads a 32-bit number of an asset.", { "asset", "offset" }, { N, N }, 2, 2, N, 1 },
};

static const mui_rt_lang_func_t methods[] = {
    { "items", "Sets the rows of a list box, roller, or combo box from `a|b|c`.", { "rows" }, { T }, 1, 1, V, 1 },
    { "push", "Adds a value to a series of a chart.", { "series", "value" }, { N, N }, 2, 2, V, 1 },
    { "set_point", "Sets a point of a chart.", { "series", "index", "value" }, { N, N, N }, 3, 3, V, 1 },
    { "point", "Reads a point of a chart.", { "series", "index" }, { N, N }, 2, 2, N, 1 },
    { "focus", "Gives the element the keyboard and encoder focus.", P0, { 0 }, 0, 0, V, 1 },
    { "on", "Attaches a handler to `\"click\"`, `\"change\"`, or `\"submit\"`.", { "event", "function" }, { T, F }, 2, 2, V, 1 },
    { "off", "Detaches the handler of an event.", { "event" }, { T }, 1, 1, V, 1 },
    { "get", "Reads a number member whose name the script builds.", { "member" }, { T }, 1, 1, N, 1 },
    { "set", "Writes a number member whose name the script builds.", { "member", "value" }, { T, N }, 2, 2, V, 1 },
    { "remove", "Deletes the element.", P0, { 0 }, 0, 0, V, 1 },
    { "clear", "Deletes all the children of the element.", P0, { 0 }, 0, 0, V, 1 },
    { "animate", "Changes a member over time.", { "member", "to", "ms", "ease" }, { T, N, N, T }, 4, 3, V, 1 },
};

static const mui_rt_lang_event_t events[] = {
    { "click", "onclick", NULL, NULL, "The user pressed a button or a dialog's button." },
    { "change", "onchange", NULL, NULL, "A value changed, or the user picked a tab." },
    { "submit", "onsubmit", NULL, NULL, "The user pressed Enter in a text field." },
    { "choice", "onchoice", NULL, NULL, "The user answered a dialog." },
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
