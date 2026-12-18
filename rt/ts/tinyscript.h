#ifndef TINYSCRIPT_H
#define TINYSCRIPT_H

#include <stdint.h>

// This is the mUI fork of tinyscript. The changes from upstream:
//   - A string literal ("text" or {text}) in an expression is a value. It is
//     a pointer to a NUL-terminated copy in a pool, so a builtin can take it
//     as a `const char *`. Use TinyScript_String() to check a value.
//   - Equal string literals are the same value, so `if a = b` compares strings.
//   - A value can have members, as in `title.text = "Hi"` and `if box.w > 10`.
//     The host reads and writes them through TinyScript_Host, and it can give
//     a meaning to a name that no variable has, such as an element's id.
//   - A value can have methods: `box.hide()` and `list.add(row, 3)`.
//   - `bind box.w = slider.value * 2` hands an expression to the host, which
//     evaluates it again with TinyScript_Eval() when it wants.
//   - `on box.click { ... }` hands a body to the host to run on an event.
//   - Arrays use brackets, as in C: `array a[3] = 1, 2, 3`, `a[i]`, and
//     `a[i] = 5`. The length is `a[-1]`. The parenthesis form is gone.

// Language features that mUI adds. Each costs code, so a build can turn it off.
#ifndef TS_METHODS
#define TS_METHODS 1    // value.method(args)
#endif
#ifndef TS_BIND
#define TS_BIND 1       // bind element.member = expression
#endif
#ifndef TS_ON
#define TS_ON 1         // on element.event { body }
#endif

// The size, in bytes, of the pool that holds string literals
// The most times one `while` statement repeats before the engine stops the
// script with TS_ERR_STOPPED. A loop that never ends would freeze a device.
// Set it to 0 for no limit.
#ifndef TS_LOOP_LIMIT
#define TS_LOOP_LIMIT 5000
#endif

#ifndef TS_STRING_POOL
#define TS_STRING_POOL 512
#endif

// language configuration options

// define VERBOSE_ERRORS to get nicer error messages at a small cost in space
// costs about 500 bytes on the Propeller
#define VERBOSE_ERRORS

// define ARRAY_SUPPORT to get support for integer arrays
// costs about 1K on the Propeller 
#define ARRAY_SUPPORT

#ifdef __propeller__
// define SMALL_PTRS to use 16 bits for pointers
// useful for machines with <= 64KB of RAM
#define SMALL_PTRS
#endif

// Comment this out if you have provided a function to
// check whether a running script should stop. This
// function should return non-zero when if the script
// should stop, 0 if not.
#define TinyScript_Stop() (0)

// errors
// all the ParseXXX functions return 0 on success, a negative
// error code otherwise
enum {
    TS_ERR_OK = 0,
    TS_ERR_NOMEM = -1,
    TS_ERR_SYNTAX = -2,
    TS_ERR_UNKNOWN_SYM = -3,
    TS_ERR_BADARGS = -4,
    TS_ERR_TOOMANYARGS = -5,
    TS_ERR_OUTOFBOUNDS = -6,
	TS_ERR_STOPPED = -7,
	TS_ERR_MEMBER = -8,     // a host function says: no such member
    TS_ERR_OK_ELSE = 1, // special internal condition
};

// we use this a lot
typedef char Byte;

//our target is machines with < 64KB of memory, so 16 bit pointers
//will do
typedef Byte *Ptr;

// strings are represented as (length,ptr) pairs
// this is done so that we can re-use variable names and similar
// substrings directly from the script text, without having
// to insert 0 into them
typedef struct {
#ifdef SMALL_PTRS
    uint16_t len_;
    uint16_t ptr_;
#else
    unsigned len_;
    const char *ptr_;
#endif
} String;

// val has to be able to hold a pointer
typedef intptr_t Val;

static inline unsigned StringGetLen(String s) { return (unsigned)s.len_; }
static inline const char *StringGetPtr(String s) { return (const char *)(intptr_t)s.ptr_; }
#ifdef SMALL_PTRS
static inline void StringSetLen(String *s, unsigned len) { s->len_ = (uint16_t)len; }
static inline void StringSetPtr(String *s, const char *ptr) { s->ptr_ = (uint16_t)(intptr_t)ptr; }
#else
static inline void StringSetLen(String *s, unsigned len) { s->len_ = len; }
static inline void StringSetPtr(String *s, const char *ptr) { s->ptr_ = ptr; }
#endif

// symbols can take the following forms:
#define INT      0x0  // integer
#define STRING   0x1  // string
#define OPERATOR 0x2  // operator; precedence in high 8 bits
#define ARG      0x3  // argument; value is offset on stack
#ifdef ARRAY_SUPPORT
#define ARRAY    0x4  // integer array
#endif
#define BUILTIN  'B'  // builtin: number of operands in high 8 bits
#define USRFUNC  'f'  // user defined a procedure; number of operands in high 8 bits
#define TOK_BINOP 'o'

#define BINOP(x) (((x)<<8)+TOK_BINOP)
#define CFUNC(x) (((x)<<8)+BUILTIN)
// mUI: a builtin whose last `o` of `x` arguments can be left out. They arrive as 0.
#define CFUNC_OPT(x, o) CFUNC((x) | ((o) << 4))

typedef struct symbol {
    String name;
    int    type;   // symbol type
    Val    value;  // symbol value, or string ptr
} Sym;

#define MAX_BUILTIN_PARAMS 4

typedef Val (*Cfunc)(Val, Val, Val, Val);
typedef Val (*Opfunc)(Val, Val);

// structure to describe a user function
typedef struct ufunc {
    String body; // pointer to the body of the function
    int nargs;   // number of args
    // names of arguments
    String argName[MAX_BUILTIN_PARAMS];
} UserFunc;

//
// global interface
//
int TinyScript_Init(void *mem, int mem_size);
int TinyScript_Define(const char *name, int toktype, Val value);
int TinyScript_Run(const char *s, int saveStrings, int topLevel);

// The functions that the host provides. Any of them may be NULL.
typedef struct {
    // Gives a value to a name that no variable or function has. Returns 0 if
    // the host doesn't know the name.
    int (*resolve)(const char *name, Val *out);
    // Reads `value.member`. Returns TS_ERR_OK, or TS_ERR_MEMBER.
    int (*get)(Val value, const char *member, Val *out);
    // Runs `value.member = new_value`. Returns TS_ERR_OK, or TS_ERR_MEMBER.
    int (*set)(Val value, const char *member, Val new_value);
    // Runs `value.method(args)`. Writes the result to `out`.
    int (*call)(Val value, const char *method, int nargs, const Val *args, Val *out);
    // Handles `bind value.member = expr`. Both strings live until
    // TinyScript_Init() runs again.
    int (*bind)(Val value, const char *member, const char *expr);
    // Handles `on value.event { body }`. The body is not a C string: it is the
    // text between the braces, and it stays valid as long as the script.
    int (*on)(Val value, const char *event, const char *body, unsigned len);
} TinyScript_Host;

// Tells the interpreter about the host. Call it after TinyScript_Init().
void TinyScript_SetHost(const TinyScript_Host *host);

// Evaluates the expression in `text`. Returns TS_ERR_OK, or an error code. It
// sees the global variables and the host's names.
int TinyScript_Eval(const char *text, Val *out);

#if TS_BIND
// Counts every read of a variable or an array. A host compares it before and
// after TinyScript_Eval() to learn whether the expression reads variables.
extern int TinyScript_var_reads;
#endif

// Returns the text of a string value, or NULL if the value isn't one. A
// builtin must call this before it reads a value as a string.
const char *TinyScript_String(Val v);

// provided by our caller
extern void outchar(int c);

// if an external function is provided, comment out the define, and uncomment the declaration
#ifndef TinyScript_Stop
extern int TinyScript_Stop();
#endif

#endif
