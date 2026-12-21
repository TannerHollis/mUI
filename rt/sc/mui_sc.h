/* SPDX-License-Identifier: Apache-2.0 */
/* mUI script: a typed, C-like language. A compiler turns source into an image of
 * bytecode, and a small VM runs it. `docs/SCRIPT_LANGUAGE_DESIGN.md` has the design.
 *
 * The compiler (`mui_sc_compile.c`) is portable C that uses `malloc()`. A PC tool
 * or a board can link it. The VM (`mui_sc_vm.c`) allocates nothing: you give it
 * one block of memory. Neither file depends on the rest of mUI or on the screen markup. */
#ifndef MUI_SC_H
#define MUI_SC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef MUI_SC_FLOAT
#define MUI_SC_FLOAT 1      /* The `float` type. 0 removes soft-float code from the VM. */
#endif
#ifndef MUI_SC_DEPTH
#define MUI_SC_DEPTH 16     /* The deepest chain of script calls. */
#endif
#ifndef MUI_SC_STACK
#define MUI_SC_STACK 48     /* The most values that expressions and arguments hold at once. */
#endif

/* ----------------------------------------------------------------- compiler */

/* One piece of source, such as one `<script>` block. */
typedef struct {
    const char *name;           /* For your own use. The compiler doesn't read it. */
    const char *text;           /* It doesn't need a final zero. */
    size_t len;
    int first_line;             /* The line number of the first line of `text`. 0 means 1. */
    /* 0 for the root script, whose variables and functions every screen sees.
     * A screen number, 1 to 255, for a script of a screen. Scripts with one
     * number share a scope, and compile in the order that you give them. */
    int screen;
    /* Optional, for a script of a screen: the screen's name. It's part of the
     * key of a `persist` variable, so that screens can change their order. */
    const char *screen_name;
    /* For the script of a template: the template's name. Leave `screen` 0. It
     * holds functions only, and a part's name in it means that part of the copy
     * where the event started. */
    const char *template_name;
} mui_sc_source_t;

/* An element with an `id` in a screen. The scripts of that screen can use the
 * `id` as a name, as in `status->text = "Ready";`. `mui_sc_xml.h` makes the list
 * from a screen's markup. */
typedef struct {
    const char *id;
    const char *tag;            /* Such as "label". It decides the members. An unknown tag has all of them. */
    int screen;                 /* 1 to 255. */
} mui_sc_element_t;

/* A template, which `template("Name")` copies. */
typedef struct {
    const char *name;
    const char *tag;                    /* of its one element */
    const mui_sc_element_t *parts;      /* The elements with an `id` in it. `screen` isn't used. */
    size_t part_count;
} mui_sc_template_t;

/* Set every field that you don't use to 0. Later versions add fields. */
typedef struct {
    const mui_sc_source_t *units;   /* Compiled together, as one program. */
    size_t unit_count;
    const mui_sc_source_t *board;   /* The `board` declarations, or NULL. */
    bool check_only;                /* Report errors, and make no image. */
    const mui_sc_element_t *elements;
    size_t element_count;
    /* The names of the data assets, so that `asset()` with another name fails.
     * NULL accepts every name. */
    const char *const *assets;
    size_t asset_count;
    const mui_sc_template_t *templates;
    size_t template_count;
    bool no_float;                  /* The firmware has `MUI_SC_FLOAT=0`, so `float` is an error. */
    /* Features that the firmware leaves out, as `MUI_SC_NEEDS_*` (in `mui_sc_bc.h`)
     * or'd together. The first use of one is an error. */
    uint16_t without;
} mui_sc_input_t;

#define MUI_SC_UNIT_BOARD (-1)

typedef struct {
    int unit;                   /* The index in `units`, or `MUI_SC_UNIT_BOARD`. */
    int line, column, length;   /* Line and column start at 1. Column and length count bytes. */
    char message[120];
    bool warning;               /* The source still compiles. */
} mui_sc_diag_t;

typedef struct {
    uint8_t *image;             /* The bytecode image, or NULL after an error or a check. */
    size_t size;
    mui_sc_diag_t *diags;       /* The errors and warnings that the compiler found. */
    size_t diag_count;
    size_t error_count;         /* 0 means that the source is right. */
} mui_sc_result_t;

/* Compiles the source. Returns true if there are no errors. Call
 * `mui_sc_result_free()` in both cases. It keeps no global state, so you can call
 * it from any thread, and it never calls `exit()` or `abort()`. */
bool mui_sc_compile(const mui_sc_input_t *input, mui_sc_result_t *result);
void mui_sc_result_free(mui_sc_result_t *result);

/* A name that the source declares, for completion in an editor. */
typedef enum {
    MUI_SC_SYM_VARIABLE,        /* Also a parameter or a local variable. */
    MUI_SC_SYM_FUNCTION,
    MUI_SC_SYM_BOARD,
    MUI_SC_SYM_EVENT
} mui_sc_symbol_kind_t;

typedef struct {
    char name[48];              /* Cut if it's longer. */
    char type[128];             /* "const int[4]", or "float mean(const int v[])". */
    char function[48];          /* The function that a parameter or a local belongs to, or "". */
    mui_sc_symbol_kind_t kind;
    int screen;                 /* 0 for the root script, which every screen sees. */
    int unit, line, column;     /* Where it's declared, as in `mui_sc_diag_t`. */
} mui_sc_symbol_t;

typedef struct {
    mui_sc_symbol_t *list;
    size_t count;
    mui_sc_result_t result;     /* The errors and warnings of the source. */
} mui_sc_symbols_t;

/* Lists what the source declares. It works on a source with errors too, as far
 * as it can, so an editor can call it while someone types. It doesn't list the
 * elements, which you gave. Returns false only if memory runs out. Call
 * `mui_sc_symbols_free()` in both cases. */
bool mui_sc_symbols(const mui_sc_input_t *input, mui_sc_symbols_t *out);
void mui_sc_symbols_free(mui_sc_symbols_t *out);

/* The C that joins a firmware to the declarations in `board.muis`. */
typedef struct {
    char *header;               /* The text of `board_api.h`. */
    char *source;               /* The text of `board_api.c`. */
    mui_sc_result_t result;     /* The errors in the declarations. */
} mui_sc_board_api_t;

/* Writes the two files for a board file. The header declares the functions that
 * you write, `board_<name>()`, and the ones that raise events,
 * `board_raise_<name>()`. The source holds the table for `mui_sc_init()`, so that
 * no signature is written by hand. Returns false if the declarations are wrong.
 * Call `mui_sc_board_api_free()` in both cases. A struct of the board file is
 * `board_<Name>_t` in the header, which fails to compile if your compiler lays it
 * out in another way than the VM does. */
bool mui_sc_board_api(const mui_sc_source_t *board, mui_sc_board_api_t *out);
void mui_sc_board_api_free(mui_sc_board_api_t *out);

/* The scripts as plain C, for a firmware with no VM and no image. */
typedef struct {
    char *header;               /* The text of `muis_scripts.h`. */
    char *source;               /* The text of `muis_scripts.c`. */
    mui_sc_result_t result;     /* The errors and warnings of the source. */
} mui_sc_c_t;

/* Writes the two files. They do what the VM does with the same scripts, except
 * that there is no step limit. They need only the C library: the header lists
 * the functions that you write, and `board_<name>()` are those of
 * `mui_sc_board_api()`. Returns false if the source is wrong. Call
 * `mui_sc_c_free()` in both cases. It is in `mui_sc_emit.c`. */
bool mui_sc_emit_c(const mui_sc_input_t *input, mui_sc_c_t *out);
void mui_sc_c_free(mui_sc_c_t *out);

/* ----------------------------------------------------------------------- VM */

typedef enum {
    MUI_SC_OK,
    MUI_SC_E_IMAGE,         /* Damaged, or made by a different version. */
    MUI_SC_E_BOARD,         /* A `board` function is missing, or its signature differs. */
    MUI_SC_E_MEMORY,        /* The block that you gave is too small. */
    MUI_SC_E_NAME,          /* No function has this name, or the arguments don't match. */
    MUI_SC_E_INDEX,         /* An index is outside its array. */
    MUI_SC_E_STACK,         /* Too deep, or a local array is too large or negative. */
    MUI_SC_E_DIVIDE,        /* Division by zero. */
    MUI_SC_E_STEPS,         /* The step limit of one call ran out. */
    MUI_SC_E_CODE,          /* The bytecode is inconsistent. */
    MUI_SC_E_BUSY,          /* A `board` function called back into the VM. */
    MUI_SC_E_ELEMENT,       /* The element is gone, lacks the member, or there are no element hooks. */
    MUI_SC_E_FLOAT,         /* The image uses `float`, and the VM is built with `MUI_SC_FLOAT=0`. */
    MUI_SC_E_FEATURE        /* The image uses a feature that this firmware leaves out, such as timers. */
} mui_sc_status_t;

/* Set to 0 to leave the asset calls out of the VM and the engine. A script that
 * uses one then traps with `MUI_SC_E_CODE`. */
#ifndef MUI_SC_ASSETS
#define MUI_SC_ASSETS 1
#endif

/* Set to 0 to leave a group of the language out of the VM and the engine. A script that
 * uses it is an error at build time if the compiler knows (`mui_sc_input_t.without`), and
 * `mui_rt_sc_start()` refuses its image if not. */
#ifndef MUI_SC_ARRAYS
#define MUI_SC_ARRAYS 1         /* Indexing arrays and copying structs. */
#endif
#ifndef MUI_SC_STRINGS
#define MUI_SC_STRINGS 1        /* `print`, `format`, `strlen()`, `strcmp()`, `strcpy()`, `strcat()`, and `parse_int()`. */
#endif
#ifndef MUI_SC_TEMPLATES
#define MUI_SC_TEMPLATES 1      /* `template()`, copies of a template, and their parts. */
#endif
#ifndef MUI_SC_ATTACH
#define MUI_SC_ATTACH 1         /* `e->on()` and `e->off()`. */
#endif
#ifndef MUI_SC_LISTS
#define MUI_SC_LISTS 1          /* `e->items()` and the points of a chart. */
#endif

/* The most bytes of an element's text that a script reads or writes, with the final zero. */
#define MUI_SC_TEXT 64

/* A value that moves between C and a script. `char`, `bool`, and elements travel in `i`. */
typedef union {
    int32_t i;
    float f;
} mui_sc_value_t;

typedef struct mui_sc_vm mui_sc_vm_t;

/* A function in C that a script calls. `args` holds one value for each scalar
 * parameter, and two for each array parameter; read an array with
 * `mui_sc_array()`. A pointer to a struct takes one value; read it with
 * `mui_sc_pointer()`. Return 0 from a `void` function. */
typedef struct {
    const char *name;
    const char *signature;      /* The result, then the parameters: `v`, `i`, `f`, `c`, `b`, `e` for an element; an array adds `[`. A struct is `{`, 8 hex digits of its layout, 4 of its size, and `}`: a pointer to it, or with `[` an array. For example "vi[c[". */
    mui_sc_value_t (*fn)(mui_sc_vm_t *vm, const mui_sc_value_t *args, void *user);
} mui_sc_board_t;

/* The most bytes of an `id` that `find()` takes, with the final zero. */
#define MUI_SC_ID 32

/* What a script asks of its host, besides reading and writing elements. */
typedef enum {
    MUI_SC_SYS_AFTER,       /* texts: handler; numbers: ms. Result: the timer, or 0. */
    MUI_SC_SYS_EVERY,       /* As `MUI_SC_SYS_AFTER`, again and again. */
    MUI_SC_SYS_CANCEL,      /* numbers: timer. Result: 1 if it was running. */
    MUI_SC_SYS_NAVIGATE,    /* texts: screen. Result: 1 if it's accepted. */
    MUI_SC_SYS_BACK,        /* Result: 1 if there is a screen to go back to. */
    MUI_SC_SYS_REMOVE,      /* texts: id. Result: 1 if it's removed. */
    MUI_SC_SYS_CLEAR,       /* texts: id. Removes its children. */
    MUI_SC_SYS_ADD,         /* texts: id, template name. Result: the copy's number, or 0. */
    MUI_SC_SYS_ANIMATE,     /* texts: id, property; numbers: target, ms. */
    MUI_SC_SYS_FIND,        /* texts: id. Result: 1 if there is such an element. */
    MUI_SC_SYS_IS,          /* texts: id; numbers: property index. Result: 1 if the element has it. */
    MUI_SC_SYS_SOURCE,      /* texts: a buffer of `MUI_SC_ID` bytes. Cast it to `char *`, write the `id` of the
                             * element where the event started, and set the result to 1. */
    MUI_SC_SYS_STOP,        /* Keeps the current click from going to the parents. */
    MUI_SC_SYS_COPY,        /* Result: the number of the copy where the event started, or 0. */
    MUI_SC_SYS_ON,          /* texts: id, handler; numbers: 0 click, 1 change, 2 submit. Result: 1 if attached. */
    MUI_SC_SYS_OFF,         /* texts: id; numbers: as above. Result: 1 if there is no handler now. */
    MUI_SC_SYS_GET,         /* texts: id, member name. Result: the number, or 0 if the element has none. */
    MUI_SC_SYS_SET,         /* texts: id, member name; numbers: value. Result: 1 if it's written. */
    MUI_SC_SYS_ITEMS,       /* texts: id, the rows as "a|b|c". Result: 1 if they're set. */
    MUI_SC_SYS_POINT_SET,   /* texts: id; numbers: series, index or -1 to push, value. Result: 1. */
    MUI_SC_SYS_POINT,       /* texts: id; numbers: series, index. Result: the value of a chart point. */
    MUI_SC_SYS_FOCUS,       /* texts: id. Result: 1. */
    MUI_SC_SYS_MILLIS,      /* Result: milliseconds since the scripts started. It wraps. */
    MUI_SC_SYS_COUNT
} mui_sc_sys_t;

/* The hooks are all optional. `save` and `load` keep `persist` variables, and
 * `load` returns false if it has no value of this size under the key. */
typedef struct {
    bool (*load)(uint32_t key, void *data, uint32_t size, void *user);
    void (*save)(uint32_t key, const void *data, uint32_t size, void *user);
    void (*print)(const char *text, void *user);
    void *user;
    uint32_t step_limit;        /* Instructions for one call. 0 is 1,000,000. */
    /* For an image in storage that the CPU can't address. Put only its first
     * part in memory (see `mui_sc_resident_size()`), and give a buffer of
     * `mui_sc_code_buffer_size()` bytes. `mui_sc_enter()` reads the code of one
     * screen into it, with `read`, which takes an offset from the start of the
     * image and returns false on failure. Leave all three 0 for an image that
     * is whole in memory: then nothing is copied. */
    bool (*read)(uint32_t offset, void *data, uint32_t size, void *user);
    void *code;
    uint32_t code_size;
    /* The elements of the current screen, by `id`. `property` is "x", "y", "w",
     * "h", "hidden", "enabled", "opacity", "checked", "value", "selected", or
     * "text". For "text", `get` gives a text that stays valid until it's copied,
     * and `set` takes `text`. The others are numbers. Return false if there is no
     * such element or it lacks the property: the script then traps. */
    bool (*get)(const char *id, const char *property, int32_t *number, const char **text, void *user);
    bool (*set)(const char *id, const char *property, int32_t number, const char *text, void *user);
    /* `what` is a `mui_sc_sys_t`, which says what `numbers` and `texts` hold. The
     * texts are valid only during the call. Put the answer in `result`, which
     * starts at 0. Return false if there is no such element, or the host can't
     * do this at all: the script then traps. */
    bool (*sys)(unsigned what, const int32_t *numbers, const char *const *texts, int32_t *result, void *user);
    /* The data assets, for `asset()` and the calls that read one. Without them,
     * a script finds no asset. `asset_find` returns a handle, or 0.
     * `asset_size` returns the bytes, or -1 for a bad handle. `asset_read` reads
     * `len` bytes at `offset`, which are inside the asset. */
    int32_t (*asset_find)(const char *name, void *user);
    int32_t (*asset_size)(int32_t handle, void *user);
    bool (*asset_read)(int32_t handle, uint32_t offset, void *data, uint32_t len, void *user);
    /* For an image that is split, with each screen stored on its own: returns
     * the `size` bytes of a screen's part, as `mui_sc_part()` gives them, or
     * NULL. They must stay valid until the next call. With it, the image that you
     * give to `mui_sc_init()` needs only its first part, and `read` isn't used. */
    const void *(*screen)(unsigned screen, uint32_t size, void *user);
} mui_sc_hooks_t;

struct mui_sc_vm {
    const uint8_t *image, *code, *funcs, *boards_tab, *persists, *screens_tab, *names;
    const uint8_t *screen_code;     /* of the screen that is loaded, or NULL */
    uint32_t lit_size, screen_code_size, screen_lit_size, image_size;
    uint16_t nscreens;
    bool running;
    const mui_sc_board_t *const *boards;
    size_t board_count;
    mui_sc_hooks_t hooks;
    uint8_t *mem;               /* globals, then the frames of running functions */
    uint32_t mem_size, globals, top, code_size;
    uint16_t nfuncs, nboards, npersists;
    int32_t stack[MUI_SC_STACK];
    uint16_t sp;
    uint8_t depth;
    uint8_t screen;             /* The screen that `mui_sc_enter()` chose, or 0. */
    char self_id[MUI_SC_ID];    /* The `id` of `mui_sc_element()` for one that the image doesn't name. */
    char copy_id[2][MUI_SC_ID]; /* The `id` of a copy or its part, while a call uses it. */
    uint8_t copy_next;
    mui_sc_status_t status;
    uint32_t runs;              /* Counts the functions that C started, so a host sees that one ran. */
    uint32_t fault_at;          /* The code offset of the last trap. */
    uint16_t fault_line;        /* The source line of the last trap, or 0. */
};

/* The bytes at the start of an image that must be in memory, from its first
 * `MUI_SC_HEADER_SIZE` bytes. Returns 0 if they aren't the start of an image. */
#define MUI_SC_HEADER_SIZE 40
uint32_t mui_sc_resident_size(const uint8_t *header);
/* The bytes of the largest screen's code, from the first part of an image. */
uint32_t mui_sc_code_buffer_size(const uint8_t *resident);

/* The part of a whole image that holds one screen's code, to store on its own:
 * screen 0 gives the first part, which has everything else. Returns false if
 * `image` isn't whole, or if the screen has no code. */
bool mui_sc_part(const uint8_t *image, size_t size, unsigned screen, const uint8_t **part, uint32_t *len);

/* Prepares `vm` to run `image`, which must stay valid and unchanged. `memory`
 * holds the variables and the local variables of running functions. Sets the
 * initial values, then loads the `persist` values. `hooks` can be NULL. Call it,
 * and `mui_sc_call()`, from the main context only. */
mui_sc_status_t mui_sc_init(mui_sc_vm_t *vm, const uint8_t *image, size_t size, void *memory, size_t memory_size,
                            const mui_sc_board_t *const *boards, size_t board_count, const mui_sc_hooks_t *hooks);

/* Starts a screen: loads its code, sets its variables to their initial values, except the
 * `static` and `persist` ones, and makes its functions the ones that
 * `mui_sc_call()` finds. Call it each time the screen loads. 0 leaves every
 * screen. */
mui_sc_status_t mui_sc_enter(mui_sc_vm_t *vm, unsigned screen);

/* What the firmware passes for one array or struct pointer parameter. */
typedef struct {
    const void *data;       /* NULL passes `NULL` for a pointer, and no elements for an array. */
    size_t count;           /* The elements of an array. A pointer ignores it. */
} mui_sc_data_t;

/* As `mui_sc_call()`, for a function that also takes arrays or struct pointers.
 * `args` holds one value for each other parameter, and `data` one entry for each
 * array or pointer, both in the order of the parameters. The VM copies the data
 * into its memory for the call, so the script's changes to it are lost.
 * `MUI_SC_E_STACK` means that the copy doesn't fit. */
mui_sc_status_t mui_sc_event(mui_sc_vm_t *vm, const char *name, const char *signature, const mui_sc_value_t *args,
                             const mui_sc_data_t *data, mui_sc_value_t *result);

/* Runs the `bind` statements of the current screen. Each one writes its member
 * only when the value of its expression differs from the last one. Call it when
 * something that they read may have changed: after `mui_sc_enter()`, after calls,
 * and when the user changes an element. Call it from the main context. */
mui_sc_status_t mui_sc_bindings(mui_sc_vm_t *vm);

/* Runs a function by name, as to raise an event. If the root script and the
 * current screen both have it, both run, the root's first, and the result is
 * the screen's. `signature` is that of the
 * function, as in `mui_sc_board_t`, and the call fails with `MUI_SC_E_NAME` if it
 * differs. Only scalar parameters. A trap stops this call and leaves the VM
 * ready for the next one. After it returns, changed `persist` values are saved.
 * Do not call it from a `board` function. */
mui_sc_status_t mui_sc_call(mui_sc_vm_t *vm, const char *name, const char *signature,
                            const mui_sc_value_t *args, mui_sc_value_t *result);

/* The signature of the function that `mui_sc_call()` would run for this name
 * now, or NULL. Use it to see whether a handler takes the element, "ve". Call it
 * from the main context. */
const char *mui_sc_signature(const mui_sc_vm_t *vm, const char *name);

/* The value that stands for an element in an `e` argument. For an `id` that the
 * image doesn't name, as of an element that a script added, it keeps the `id`
 * in `vm`, until the next such call. Returns false if the `id` is longer than
 * `MUI_SC_ID - 1` bytes. Call it from the main context. */
bool mui_sc_element(mui_sc_vm_t *vm, const char *id, mui_sc_value_t *value);

/* Reads an array argument of a `board` function: `args` points at its two
 * values. Returns the elements and their count, or NULL if they aren't inside
 * the VM's memory. The pointer is valid only during the call. */
void *mui_sc_array(mui_sc_vm_t *vm, const mui_sc_value_t *args, size_t element_size, size_t *count);

/* Reads a struct pointer argument of a `board` function. Returns NULL if the
 * script passed `NULL`, or if `size` bytes there aren't inside the VM's memory.
 * The pointer is valid only during the call. */
void *mui_sc_pointer(mui_sc_vm_t *vm, const mui_sc_value_t *arg, size_t size);

const char *mui_sc_status_text(mui_sc_status_t status);

#ifdef __cplusplus
}
#endif
#endif
