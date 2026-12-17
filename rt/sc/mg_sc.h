/* mgui script: a typed, C-like language. A compiler turns source into an image of
 * bytecode, and a small VM runs it. `docs/SCRIPT_LANGUAGE_DESIGN.md` has the design.
 *
 * The compiler (`mg_sc_compile.c`) is portable C that uses `malloc()`. A PC tool
 * or a board can link it. The VM (`mg_sc_vm.c`) allocates nothing: you give it
 * one block of memory. Neither file depends on the rest of mgui or on XML. */
#ifndef MG_SC_H
#define MG_SC_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef MG_SC_FLOAT
#define MG_SC_FLOAT 1       /* The `float` type. 0 removes soft-float code from the VM. */
#endif
#ifndef MG_SC_DEPTH
#define MG_SC_DEPTH 16      /* The deepest chain of script calls. */
#endif
#ifndef MG_SC_STACK
#define MG_SC_STACK 48      /* The most values that expressions and arguments hold at once. */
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
} mg_sc_source_t;

/* An element with an `id` in a screen. The scripts of that screen can use the
 * `id` as a name, as in `status->text = "Ready";`. `mg_sc_xml.h` makes the list
 * from a screen's XML. */
typedef struct {
    const char *id;
    const char *tag;            /* Such as "label". It decides the members. An unknown tag has all of them. */
    int screen;                 /* 1 to 255. */
} mg_sc_element_t;

/* Set every field that you don't use to 0. Later versions add fields. */
typedef struct {
    const mg_sc_source_t *units;    /* Compiled together, as one program. */
    size_t unit_count;
    const mg_sc_source_t *board;    /* The `board` declarations, or NULL. */
    bool check_only;                /* Report errors, and make no image. */
    const mg_sc_element_t *elements;
    size_t element_count;
} mg_sc_input_t;

#define MG_SC_UNIT_BOARD (-1)

typedef struct {
    int unit;                   /* The index in `units`, or `MG_SC_UNIT_BOARD`. */
    int line, column, length;   /* Line and column start at 1. Column and length count bytes. */
    char message[120];
    bool warning;               /* The source still compiles. */
} mg_sc_diag_t;

typedef struct {
    uint8_t *image;             /* The bytecode image, or NULL after an error or a check. */
    size_t size;
    mg_sc_diag_t *diags;        /* The errors and warnings that the compiler found. */
    size_t diag_count;
    size_t error_count;         /* 0 means that the source is right. */
} mg_sc_result_t;

/* Compiles the source. Returns true if there are no errors. Call
 * `mg_sc_result_free()` in both cases. It keeps no global state, so you can call
 * it from any thread, and it never calls `exit()` or `abort()`. */
bool mg_sc_compile(const mg_sc_input_t *input, mg_sc_result_t *result);
void mg_sc_result_free(mg_sc_result_t *result);

/* A name that the source declares, for completion in an editor. */
typedef enum {
    MG_SC_SYM_VARIABLE,         /* Also a parameter or a local variable. */
    MG_SC_SYM_FUNCTION,
    MG_SC_SYM_BOARD,
    MG_SC_SYM_EVENT
} mg_sc_symbol_kind_t;

typedef struct {
    char name[48];              /* Cut if it's longer. */
    char type[128];             /* "const int[4]", or "float mean(const int v[])". */
    char function[48];          /* The function that a parameter or a local belongs to, or "". */
    mg_sc_symbol_kind_t kind;
    int screen;                 /* 0 for the root script, which every screen sees. */
    int unit, line, column;     /* Where it's declared, as in `mg_sc_diag_t`. */
} mg_sc_symbol_t;

typedef struct {
    mg_sc_symbol_t *list;
    size_t count;
    mg_sc_result_t result;      /* The errors and warnings of the source. */
} mg_sc_symbols_t;

/* Lists what the source declares. It works on a source with errors too, as far
 * as it can, so an editor can call it while someone types. It doesn't list the
 * elements, which you gave. Returns false only if memory runs out. Call
 * `mg_sc_symbols_free()` in both cases. */
bool mg_sc_symbols(const mg_sc_input_t *input, mg_sc_symbols_t *out);
void mg_sc_symbols_free(mg_sc_symbols_t *out);

/* The C that joins a firmware to the declarations in `board.mgs`. */
typedef struct {
    char *header;               /* The text of `board_api.h`. */
    char *source;               /* The text of `board_api.c`. */
    mg_sc_result_t result;      /* The errors in the declarations. */
} mg_sc_board_api_t;

/* Writes the two files for a board file. The header declares the functions that
 * you write, `board_<name>()`, and the ones that raise events,
 * `board_raise_<name>()`. The source holds the table for `mg_sc_init()`, so that
 * no signature is written by hand. Returns false if the declarations are wrong.
 * Call `mg_sc_board_api_free()` in both cases. A struct of the board file is
 * `board_<Name>_t` in the header, which fails to compile if your compiler lays it
 * out in another way than the VM does. */
bool mg_sc_board_api(const mg_sc_source_t *board, mg_sc_board_api_t *out);
void mg_sc_board_api_free(mg_sc_board_api_t *out);

/* The scripts as plain C, for a firmware with no VM and no image. */
typedef struct {
    char *header;               /* The text of `mgs_scripts.h`. */
    char *source;               /* The text of `mgs_scripts.c`. */
    mg_sc_result_t result;      /* The errors and warnings of the source. */
} mg_sc_c_t;

/* Writes the two files. They do what the VM does with the same scripts, except
 * that there is no step limit. They need only the C library: the header lists
 * the functions that you write, and `board_<name>()` are those of
 * `mg_sc_board_api()`. Returns false if the source is wrong. Call
 * `mg_sc_c_free()` in both cases. It is in `mg_sc_emit.c`. */
bool mg_sc_emit_c(const mg_sc_input_t *input, mg_sc_c_t *out);
void mg_sc_c_free(mg_sc_c_t *out);

/* ----------------------------------------------------------------------- VM */

typedef enum {
    MG_SC_OK,
    MG_SC_E_IMAGE,          /* Damaged, or made by a different version. */
    MG_SC_E_BOARD,          /* A `board` function is missing, or its signature differs. */
    MG_SC_E_MEMORY,         /* The block that you gave is too small. */
    MG_SC_E_NAME,           /* No function has this name, or the arguments don't match. */
    MG_SC_E_INDEX,          /* An index is outside its array. */
    MG_SC_E_STACK,          /* Too deep, or a local array is too large or negative. */
    MG_SC_E_DIVIDE,         /* Division by zero. */
    MG_SC_E_STEPS,          /* The step limit of one call ran out. */
    MG_SC_E_CODE,           /* The bytecode is inconsistent. */
    MG_SC_E_BUSY,           /* A `board` function called back into the VM. */
    MG_SC_E_ELEMENT         /* The element is gone, lacks the member, or there are no element hooks. */
} mg_sc_status_t;

/* The most bytes of an element's text that a script reads or writes, with the final zero. */
#define MG_SC_TEXT 64

/* A value that moves between C and a script. `char`, `bool`, and elements travel in `i`. */
typedef union {
    int32_t i;
    float f;
} mg_sc_value_t;

typedef struct mg_sc_vm mg_sc_vm_t;

/* A function in C that a script calls. `args` holds one value for each scalar
 * parameter, and two for each array parameter; read an array with
 * `mg_sc_array()`. A pointer to a struct takes one value; read it with
 * `mg_sc_pointer()`. Return 0 from a `void` function. */
typedef struct {
    const char *name;
    const char *signature;      /* The result, then the parameters: `v`, `i`, `f`, `c`, `b`, `e` for an element; an array adds `[`. A struct is `{`, 8 hex digits of its layout, 4 of its size, and `}`: a pointer to it, or with `[` an array. For example "vi[c[". */
    mg_sc_value_t (*fn)(mg_sc_vm_t *vm, const mg_sc_value_t *args, void *user);
} mg_sc_board_t;

/* The most bytes of an `id` that `find()` takes, with the final zero. */
#define MG_SC_ID 32

/* What a script asks of its host, besides reading and writing elements. */
typedef enum {
    MG_SC_SYS_AFTER,        /* texts: handler; numbers: ms. Result: the timer, or 0. */
    MG_SC_SYS_EVERY,        /* As `MG_SC_SYS_AFTER`, again and again. */
    MG_SC_SYS_CANCEL,       /* numbers: timer. Result: 1 if it was running. */
    MG_SC_SYS_NAVIGATE,     /* texts: screen. Result: 1 if it's accepted. */
    MG_SC_SYS_BACK,         /* Result: 1 if there is a screen to go back to. */
    MG_SC_SYS_REMOVE,       /* texts: id. Result: 1 if it's removed. */
    MG_SC_SYS_CLEAR,        /* texts: id. Removes its children. */
    MG_SC_SYS_APPEND,       /* texts: id, XML. Result: 1 if it's added. */
    MG_SC_SYS_ANIMATE,      /* texts: id, property; numbers: target, ms. */
    MG_SC_SYS_FIND,         /* texts: id. Result: 1 if there is such an element. */
    MG_SC_SYS_IS,           /* texts: id; numbers: property index. Result: 1 if the element has it. */
    MG_SC_SYS_COUNT
} mg_sc_sys_t;

/* The hooks are all optional. `save` and `load` keep `persist` variables, and
 * `load` returns false if it has no value of this size under the key. */
typedef struct {
    bool (*load)(uint32_t key, void *data, uint32_t size, void *user);
    void (*save)(uint32_t key, const void *data, uint32_t size, void *user);
    void (*print)(const char *text, void *user);
    void *user;
    uint32_t step_limit;        /* Instructions for one call. 0 is 1,000,000. */
    /* For an image in storage that the CPU can't address. Put only its first
     * part in memory (see `mg_sc_resident_size()`), and give a buffer of
     * `mg_sc_code_buffer_size()` bytes. `mg_sc_enter()` reads the code of one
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
    /* `what` is a `mg_sc_sys_t`, which says what `numbers` and `texts` hold. The
     * texts are valid only during the call. Put the answer in `result`, which
     * starts at 0. Return false if there is no such element, or the host can't
     * do this at all: the script then traps. */
    bool (*sys)(unsigned what, const int32_t *numbers, const char *const *texts, int32_t *result, void *user);
} mg_sc_hooks_t;

struct mg_sc_vm {
    const uint8_t *image, *code, *funcs, *boards_tab, *persists, *screens_tab, *names;
    const uint8_t *screen_code;     /* of the screen that is loaded, or NULL */
    uint32_t lit_size, screen_code_size, screen_lit_size, image_size;
    uint16_t nscreens;
    bool running;
    const mg_sc_board_t *const *boards;
    size_t board_count;
    mg_sc_hooks_t hooks;
    uint8_t *mem;               /* globals, then the frames of running functions */
    uint32_t mem_size, globals, top, code_size;
    uint16_t nfuncs, nboards, npersists;
    int32_t stack[MG_SC_STACK];
    uint16_t sp;
    uint8_t depth;
    uint8_t screen;             /* The screen that `mg_sc_enter()` chose, or 0. */
    char self_id[MG_SC_ID];     /* The `id` of `mg_sc_element()` for one that the image doesn't name. */
    mg_sc_status_t status;
    uint32_t runs;              /* Counts the functions that C started, so a host sees that one ran. */
    uint32_t fault_at;          /* The code offset of the last trap. */
    uint16_t fault_line;        /* The source line of the last trap, or 0. */
};

/* The bytes at the start of an image that must be in memory, from its first
 * `MG_SC_HEADER_SIZE` bytes. Returns 0 if they aren't the start of an image. */
#define MG_SC_HEADER_SIZE 40
uint32_t mg_sc_resident_size(const uint8_t *header);
/* The bytes of the largest screen's code, from the first part of an image. */
uint32_t mg_sc_code_buffer_size(const uint8_t *resident);

/* Prepares `vm` to run `image`, which must stay valid and unchanged. `memory`
 * holds the variables and the local variables of running functions. Sets the
 * initial values, then loads the `persist` values. `hooks` can be NULL. Call it,
 * and `mg_sc_call()`, from the main context only. */
mg_sc_status_t mg_sc_init(mg_sc_vm_t *vm, const uint8_t *image, size_t size, void *memory, size_t memory_size,
                          const mg_sc_board_t *const *boards, size_t board_count, const mg_sc_hooks_t *hooks);

/* Starts a screen: loads its code, sets its variables to their initial values, except the
 * `static` and `persist` ones, and makes its functions the ones that
 * `mg_sc_call()` finds. Call it each time the screen loads. 0 leaves every
 * screen. */
mg_sc_status_t mg_sc_enter(mg_sc_vm_t *vm, unsigned screen);

/* What the firmware passes for one array or struct pointer parameter. */
typedef struct {
    const void *data;       /* NULL passes `NULL` for a pointer, and no elements for an array. */
    size_t count;           /* The elements of an array. A pointer ignores it. */
} mg_sc_data_t;

/* As `mg_sc_call()`, for a function that also takes arrays or struct pointers.
 * `args` holds one value for each other parameter, and `data` one entry for each
 * array or pointer, both in the order of the parameters. The VM copies the data
 * into its memory for the call, so the script's changes to it are lost.
 * `MG_SC_E_STACK` means that the copy doesn't fit. */
mg_sc_status_t mg_sc_event(mg_sc_vm_t *vm, const char *name, const char *signature, const mg_sc_value_t *args,
                           const mg_sc_data_t *data, mg_sc_value_t *result);

/* Runs the `bind` statements of the current screen. Each one writes its member
 * only when the value of its expression differs from the last one. Call it when
 * something that they read may have changed: after `mg_sc_enter()`, after calls,
 * and when the user changes an element. Call it from the main context. */
mg_sc_status_t mg_sc_bindings(mg_sc_vm_t *vm);

/* Runs a function by name, as to raise an event. If the root script and the
 * current screen both have it, both run, the root's first, and the result is
 * the screen's. `signature` is that of the
 * function, as in `mg_sc_board_t`, and the call fails with `MG_SC_E_NAME` if it
 * differs. Only scalar parameters. A trap stops this call and leaves the VM
 * ready for the next one. After it returns, changed `persist` values are saved.
 * Do not call it from a `board` function. */
mg_sc_status_t mg_sc_call(mg_sc_vm_t *vm, const char *name, const char *signature,
                          const mg_sc_value_t *args, mg_sc_value_t *result);

/* The signature of the function that `mg_sc_call()` would run for this name
 * now, or NULL. Use it to see whether a handler takes the element, "ve". Call it
 * from the main context. */
const char *mg_sc_signature(const mg_sc_vm_t *vm, const char *name);

/* The value that stands for an element in an `e` argument. For an `id` that the
 * image doesn't name, as of an element that a script added, it keeps the `id`
 * in `vm`, until the next such call. Returns false if the `id` is longer than
 * `MG_SC_ID - 1` bytes. Call it from the main context. */
bool mg_sc_element(mg_sc_vm_t *vm, const char *id, mg_sc_value_t *value);

/* Reads an array argument of a `board` function: `args` points at its two
 * values. Returns the elements and their count, or NULL if they aren't inside
 * the VM's memory. The pointer is valid only during the call. */
void *mg_sc_array(mg_sc_vm_t *vm, const mg_sc_value_t *args, size_t element_size, size_t *count);

/* Reads a struct pointer argument of a `board` function. Returns NULL if the
 * script passed `NULL`, or if `size` bytes there aren't inside the VM's memory.
 * The pointer is valid only during the call. */
void *mg_sc_pointer(mg_sc_vm_t *vm, const mg_sc_value_t *arg, size_t size);

const char *mg_sc_status_text(mg_sc_status_t status);

#ifdef __cplusplus
}
#endif
#endif
