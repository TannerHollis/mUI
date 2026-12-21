/* SPDX-License-Identifier: Apache-2.0 */
/* The bytecode image, shared by the compiler and the VM. All numbers are little-endian.
 *
 *   header     MUI_SC_HEADER bytes: "MUSC", version, needs, u16 functions, u16 boards,
 *              u16 persists, u32 globals size, u32 code size, u32 names size,
 *              u32 resident size, u32 CRC-32 of bytes 32 to the resident size,
 *              u32 root literal size, u16 screens, u16 more needs and 0,
 *              u32 stack size, with `MUI_SC_STACK_GROWS`
 *   functions  16 bytes each: u32 name, u32 signature, u32 code offset,
 *              u16 frame size, u8 argument cells, u8 screen
 *   boards     8 bytes each: u32 name, u32 signature
 *   persists   12 bytes each: u32 key, u32 address, u32 size
 *   screens    20 bytes each: u8 number, 3 zeros, u32 offset in the image,
 *              u32 code size, u32 literal size, u32 CRC-32 of the code and literals
 *   root code, then its literals
 *   names      strings that end with a zero byte
 *   then, after the resident size, each screen: its code, then its literals
 *
 * A function's code offset is in the code of its screen, or in the root code.
 *
 * Function 0 sets the initial values of what stays for as long as the VM. A
 * function named "@enter" sets the other variables of its screen, and one named
 * "@bind" runs its `bind` statements. The script's own `on_open` and
 * `on_close` run when the screen is entered and left. Elements and other things
 * that a screen holds are never offsets or markup in the code, so the screen format
 * can change without changing the bytecode. */
#ifndef MUI_SC_BC_H
#define MUI_SC_BC_H

#include <stdint.h>

#define MUI_SC_VERSION 11
#define MUI_SC_NEEDS_FLOAT 1u   /* header bytes 5 and 38: what the firmware must have, as these bits */
#define MUI_SC_NEEDS_TIMERS 2u  /* `after`, `every`, `cancel`: `MUI_USE_TIMERS` */
#define MUI_SC_NEEDS_ANIM 4u    /* `animate`: `MUI_USE_ANIM` */
#define MUI_SC_NEEDS_ASSETS 8u  /* `asset()` and the others: `MUI_USE_ASSETS` */
#define MUI_SC_NEEDS_WATCH 16u  /* `bind`: always there */
#define MUI_SC_NEEDS_EASING 32u /* `"overshoot"` and `"bounce"`: `MUI_USE_ANIM` */
#define MUI_SC_NEEDS_ARRAYS 64u     /* indexing arrays and copying structs: always there */
#define MUI_SC_NEEDS_STRINGS 128u   /* `print`, `format`, `strlen()` and the other text functions: `MUI_USE_STRINGS` */
#define MUI_SC_NEEDS_TEMPLATES 256u /* `template()`, copies of a template, and their parts: `MUI_USE_TEMPLATES` */
#define MUI_SC_NEEDS_ATTACH 512u    /* `e->on()` and `e->off()`: always there */
#define MUI_SC_NEEDS_LISTS 1024u    /* `e->items()` and the chart points: always there */
#define MUI_SC_NEEDS_COUNT 11
#define MUI_SC_NEEDS_NAMES { "MUI_USE_FLOAT", "MUI_USE_TIMERS", "MUI_USE_ANIM", "MUI_USE_ASSETS", "?", \
                             "MUI_USE_ANIM", "?", "MUI_USE_STRINGS", "MUI_USE_TEMPLATES", \
                             "?", "?" }
/* What an image needs: bits 0 to 7 are in byte 5, and bits 8 to 15 are in byte 38. */
#define MUI_SC_NEEDS_OF(image) ((unsigned)((image)[5] | ((image)[38] << 8)))
#define MUI_SC_HEADER 44
/* The stack size at byte 40: the most bytes of the frames of any chain of calls that
 * the VM allows. The top bit says that arrays take more, whose sizes only the running
 * program knows. */
#define MUI_SC_STACK_GROWS 0x80000000u
#define MUI_SC_STACK_MASK 0x0FFFFFFFu
#define MUI_SC_SCREEN 20
#define MUI_SC_FUNC   16
#define MUI_SC_BOARD  8
#define MUI_SC_PERSIST 12
#define MUI_SC_PARAMS 16        /* The most argument cells of one function. */

/* Operands follow the opcode. u16 and i16 take 2 bytes. A jump is relative to
 * the byte after its operand. An array value on the stack is its address, then
 * its length. */
enum {
    OP_LINE,        /* u16 line */
    OP_PUSH8,       /* i8 */
    OP_PUSH32,      /* i32 */
    OP_ADDG,        /* u16 offset in the globals: push the address */
    OP_ADDL,        /* u16 offset in the frame: push the address */
    OP_ADDG32,      /* u32 */
    OP_LD1, OP_LD4, /* address -> value */
    OP_ST1, OP_ST4, /* address value -> value */
    OP_LDREF,       /* u16 slot: -> address length */
    OP_STREF,       /* u16 slot: address length -> */
    OP_INDEX,       /* u8 element size: address length index -> address */
    OP_LEN,         /* address length -> length */
    OP_ALLOCA,      /* u8 element size: length -> address length */
    OP_MARK,        /* u16 slot: saves the top of the frames */
    OP_RESET,       /* u16 slot: frees what ALLOCA took since MARK */
    OP_ZERO,        /* address bytes -> */
    OP_STRINIT,     /* u32 address, u32 offset in the literals of this code, u16 bytes */
    OP_DUP, OP_DROP,
    OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD, OP_NEG,
    OP_AND, OP_OR, OP_XOR, OP_SHL, OP_SHR, OP_BNOT,
    OP_EQ, OP_NE, OP_LT, OP_LE, OP_GT, OP_GE,
    OP_NOT, OP_BOOL, OP_CHAR,
    OP_FADD, OP_FSUB, OP_FMUL, OP_FDIV, OP_FNEG,
    OP_FEQ, OP_FNE, OP_FLT, OP_FLE, OP_FGT, OP_FGE,
    OP_I2F, OP_I2F1,        /* OP_I2F1 converts the value under the top one */
    OP_F2I,
    OP_JMP, OP_JZ, OP_JNZ,  /* i16; JZ and JNZ pop */
    OP_CALL,        /* u16 function */
    OP_BOARD,       /* u16 board function, u8 argument cells */
    OP_RET,         /* no result */
    OP_RETV,        /* the result stays on the stack */
    OP_PRINTI, OP_PRINTF, OP_PRINTS,
    OP_STRLEN,      /* array -> length */
    OP_PARSEINT,    /* array -> the number that the text starts with */
    OP_STRCMP,      /* array array -> -1, 0, or 1 */
    OP_STRCPY,      /* array array -> */
    OP_STRCAT,       /* array array -> */
    OP_EGET,        /* u8 property: element -> number */
    OP_ESET,        /* u8 property: element, number -> number */
    OP_EGETS,       /* element, address, capacity: copies the text there */
    OP_ESETS,       /* element, address, capacity: sets the text */
    OP_SYS,         /* u8 `mui_sc_sys_t`: the arguments of `MUI_SC_SYS_ARGS` -> a result, if any */
    OP_FMT,         /* u8 kind, u8 width or decimals: array, value -> appends the number to the string */
    OP_COPY,        /* u16 bytes: to, from -> to. Copies a struct. */
    OP_INDEXW,      /* u16 element size: as `OP_INDEX`, for an array of structs */
    OP_ASSET,       /* u8 `AS_*`, u16 size. `AS_FIND`: name -> handle. `AS_SIZE`: handle -> bytes.
                     * `AS_GET`: handle, offset -> value; `size` is the width, plus 8 if signed.
                     * `AS_READ`: handle, offset, to, count -> count; `size` is that of an element.
                     * `AS_TEXT`: handle, offset, to, capacity -> bytes */
    OP_NEW,         /* u16 name of a template: parent element -> the new copy, or NULL */
    OP_PART,        /* u16 name: a copy -> its element with this `id` */
    OP_HERE,        /* u16 name: that element of the copy where the event started, or `MUI_SC_WHOLE` for the copy */
};

/* For each `mui_sc_sys_t`: the result, then the arguments. `v`, `b`, `i`, and `e`
 * are as in a function signature. An argument `s` is a string, address and
 * length; `f` is a function name, as an offset in the names; `a` is the address
 * of the `MUI_MAX_SCRIPT_ID` bytes that keep the `id` that `find` found. */
#define MUI_SC_SYS_ARGS { "iif", "iif", "bi", "bs", "b", "be", "be", "ief", "besiii", "eas", "eei", "ea", "v", "i", \
                          "beif", "bei", "ies", "besi", "bes", "beiii", "ieii", "be", "i" }

/* The fourth argument of `animate`. The host receives the index. */
#define MUI_SC_EASE_NAMES { "linear", "in", "out", "inout", "overshoot", "bounce" }
#define MUI_SC_EASE_OUT 2

enum { AS_FIND, AS_SIZE, AS_GET, AS_READ, AS_TEXT };

/* `NULL`, as a pointer or an element. No address is this far, also after the
 * offset of a field is added to it. */
#define MUI_SC_NULL INT32_MIN

/* A copy of a template, or a part of one, is an element with this bit, the
 * copy's number from bit 16, and the part's name in the low 16 bits */
#define MUI_SC_COPY  0x10000000
#define MUI_SC_ON_SCREEN 0x30000000  /* as the parent for `OP_NEW`: the current screen */
#define MUI_SC_WHOLE 0xFFFF     /* in place of a name: the copy itself */

/* What `OP_FMT` appends. `FMT_FIXED` has a fixed count of decimals. */
enum { FMT_INT, FMT_CHAR, FMT_FLOAT, FMT_FIXED };

/* The properties of an element, in the order of the operand of `OP_EGET` */
enum { PR_X, PR_Y, PR_W, PR_H, PR_HIDDEN, PR_ENABLED, PR_OPACITY, PR_CHECKED, PR_VALUE, PR_SELECTED, PR_CHOICE, PR_TEXT, PR_COUNT };
#define MUI_SC_PROP_NAMES { "x", "y", "w", "h", "hidden", "enabled", "opacity", "checked", "value", "selected", "choice", "text" }

/* Where the table of screens starts in an image, from its header */
uint32_t mui_sc_screens_offset(const uint8_t *header);

#endif
