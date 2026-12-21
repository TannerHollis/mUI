/* SPDX-License-Identifier: Apache-2.0 */
/* The VM. It checks every access to memory, every jump, and every stack move, so
 * a wrong image can't read or write outside the image and the memory block. */
#include <string.h>

#include "mui/mui_sc.h"
#include "mui_sc_bc.h"

#if MUI_USE_SCRIPTS

typedef struct { uint32_t pc, fp, top; bool screen; } frame_t;

static uint16_t rd16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t rd32(const uint8_t *p) { return (uint32_t)rd16(p) | ((uint32_t)rd16(p + 2) << 16); }

static uint32_t crc32(const uint8_t *p, size_t n)
{
    uint32_t c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *p++;
        for (int i = 0; i < 8; i++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

const char *mui_sc_status_text(mui_sc_status_t status)
{
    static const char *const text[] = { "ok", "bad image", "missing board function", "out of memory", "no such function",
                                        "index out of range", "stack overflow", "division by zero", "step limit", "bad code", "busy",
                                        "no such element or member",
                                        "the image uses float, and this firmware has none",
                                        "the image uses a feature that this firmware leaves out" };
    return (unsigned)status < sizeof text / sizeof text[0] ? text[status] : "?";
}

/* A string in the names pool. The pool ends with a zero byte, so it is terminated. */
static const char *name_at(const mui_sc_vm_t *vm, uint32_t off)
{
    uint32_t size = rd32(vm->image + 20);
    return off < size ? (const char *)vm->names + off : "";
}

static uint8_t *at(mui_sc_vm_t *vm, uint32_t addr, uint32_t size)
{
    return addr <= vm->mem_size && size <= vm->mem_size - addr ? vm->mem + addr : NULL;
}

void *mui_sc_array(mui_sc_vm_t *vm, const mui_sc_value_t *args, size_t element_size, size_t *count)
{
    uint32_t n = (uint32_t)args[1].i;
    *count = 0;
    if (!element_size || n > vm->mem_size / element_size) return NULL;
    uint8_t *p = at(vm, (uint32_t)args[0].i, (uint32_t)(n * element_size));
    if (p) *count = n;
    return p;
}

void *mui_sc_pointer(mui_sc_vm_t *vm, const mui_sc_value_t *arg, size_t size)
{
    return size && size <= vm->mem_size ? at(vm, (uint32_t)arg->i, (uint32_t)size) : NULL;
}

#if MUI_USE_STRINGS
/* Writes `v` in decimal, and returns the end */
static char *number_text(char *out, uint32_t v)
{
    char digits[10];
    int n = 0;
    do digits[n++] = (char)('0' + v % 10u); while ((v /= 10u) != 0);
    while (n) *out++ = digits[--n];
    *out = 0;
    return out;
}
#endif

#if MUI_USE_FLOAT
static float as_float(int32_t v) { float f; memcpy(&f, &v, 4); return f; }
static int32_t as_int(float f) { int32_t v; memcpy(&v, &f, 4); return v; }

/* On a part without a floating-point unit, each float operation links its own routine from the
 * compiler's library. Comparisons, subtraction, and conversions to unsigned work on the bits
 * instead, so that addition, multiplication, and division are the only large routines. */
#define F_INF    0x7F800000u            /* infinity without its sign; a larger number is NaN */
#define F_2_31   0x4F000000u            /* 2^31 */
#define F_BIG    0x4F7FFFFF             /* 4294967040, the largest float below 2^32 */
#define NEGATE(v) ((int32_t)((uint32_t)(v) ^ 0x80000000u))

/* Returns 0 if `a` is less than `b`, 1 if they are equal, 2 if it is more, and 3 if one is NaN.
 * Without their signs, floats sort like integers. */
static unsigned float_order(int32_t a, int32_t b)
{
    if (((uint32_t)a & INT32_MAX) > F_INF || ((uint32_t)b & INT32_MAX) > F_INF) return 3;
    if (a < 0) a = (int32_t)(0x80000000u - (uint32_t)a);        /* a larger size is a smaller number, and -0 is 0 */
    if (b < 0) b = (int32_t)(0x80000000u - (uint32_t)b);
    return a < b ? 0u : a > b ? 2u : 1u;
}

/* For OP_FEQ, OP_FNE, OP_FLT, OP_FLE, OP_FGT, and OP_FGE: bit n is the result for order n */
static const uint8_t k_float_compare[] = { 2, 13, 1, 3, 4, 6 };

#if MUI_USE_STRINGS
/* Writes a float with `n` decimals. `trim` leaves out the zeros at the end.
 * `printf()` often leaves floats out on a small part. */
static void float_text(char *out, int32_t bits, unsigned n, bool trim)
{
    uint32_t scale = 1;
    for (unsigned i = 0; i < n; i++) scale *= 10u;
    if (((uint32_t)bits & INT32_MAX) > F_INF) { strcpy(out, "nan"); return; }
    if (bits < 0) {
        bits = NEGATE(bits);
        if (bits) *out++ = '-';                 /* -0 has no sign */
    }
    if (bits >= F_BIG) { strcpy(out, "big"); return; }
    /* The number is a 24-bit mantissa, and the lowest `below` bits of it are the fraction */
    const uint32_t mantissa = ((uint32_t)bits & 0x7FFFFFu) | 0x800000u;
    const int below = 150 - (bits >> 23);
    uint32_t whole = below <= 0 ? mantissa << -below : below < 24 ? mantissa >> below : 0u;
    float rest = below <= 0 ? 0.0f : as_float(bits);
    if (below > 0 && below < 24) rest += as_float(NEGATE(bits >> below << below));
    uint32_t part = (uint32_t)(int32_t)(rest * (float)(int32_t)scale + 0.5f);
    if (part >= scale) { part -= scale; whole++; }
    out = number_text(out, whole);
    if (trim ? !part : !n) return;
    *out++ = '.';
    for (scale /= 10u; trim ? part : scale; scale /= 10u) {
        *out++ = (char)('0' + part / scale);
        part %= scale;
    }
    *out = 0;
}
#endif
#endif

#if MUI_USE_STRINGS
/* The text of one number for `OP_FMT`, in at most 23 bytes */
static void format_number(char *out, unsigned kind, unsigned n, int32_t v)
{
    char *p = out;
#if MUI_USE_FLOAT
    if (kind == FMT_FLOAT) { float_text(out, v, 3, true); return; }
    if (kind == FMT_FIXED) { float_text(out, v, n > 6 ? 6 : n, false); return; }
#endif
    if (kind == FMT_CHAR) { p[0] = (char)v; p[1] = 0; return; }
    char digits[12];
    uint32_t u = v < 0 ? 0u - (uint32_t)v : (uint32_t)v;
    size_t len = (size_t)(number_text(digits, u) - digits), sign = v < 0;
    if (n > 20) n = 20;
    if (sign) *p++ = '-';
    for (size_t i = len + sign; i < n; i++) *p++ = '0';         /* `%03d` */
    memcpy(p, digits, len + 1);
}
#endif

/* The length of the string in an array, which is at most the array's length */
#if MUI_USE_STRINGS
/* The number that a text starts with, or 0. Too large a number stops at the largest. */
static int32_t parse_int(const uint8_t *s, uint32_t cap)
{
    uint32_t i = 0, v = 0;
    while (i < cap && (s[i] == ' ' || s[i] == '\t')) i++;
    bool minus = i < cap && s[i] == '-';
    if (i < cap && (s[i] == '-' || s[i] == '+')) i++;
    uint32_t most = minus ? 0x80000000u : 0x7fffffffu;
    for (; i < cap && s[i] >= '0' && s[i] <= '9'; i++) {
        uint32_t digit = (uint32_t)(s[i] - '0');
        v = v > (most - digit) / 10u ? most : v * 10u + digit;
    }
    return (int32_t)(minus ? 0u - v : v);
}
#endif

static uint32_t str_len(const uint8_t *p, uint32_t cap)
{
    uint32_t n = 0;
    while (n < cap && p[n]) n++;
    return n;
}

static const char *const prop_name[PR_COUNT] = MUI_SC_PROP_NAMES;
static const char *const sys_args[MUI_SC_SYS_COUNT] = MUI_SC_SYS_ARGS;

/* An element is -1 for `NULL`, an offset in the names, or one of these */
#define EL_FOUND 0x40000000     /* plus the address of the `id` that `find` kept */
#define EL_SELF  0x20000000     /* `vm->self_id` */

/* "#12" for a copy, and "#12.title" for a part of it */
static const char *copy_id(mui_sc_vm_t *vm, int32_t element)
{
    char *out = vm->copy_id[vm->copy_next ^= 1], digits[5];
    unsigned number = ((uint32_t)element >> 16) & 0xFFFu, name = (uint32_t)element & 0xFFFFu;
    size_t n = 0;
    int d = 0;
    do digits[d++] = (char)('0' + number % 10); while ((number /= 10) != 0);
    out[n++] = '#';
    while (d) out[n++] = digits[--d];
    if (name != MUI_SC_WHOLE) {
        const char *part = name_at(vm, name);
        out[n++] = '.';
        while (*part && n < MUI_MAX_SCRIPT_ID - 1) out[n++] = *part++;
    }
    out[n] = 0;
    return out;
}

static const char *id_of(mui_sc_vm_t *vm, int32_t element)
{
    if (element == MUI_SC_NULL || element == MUI_SC_ON_SCREEN) return "";
    if (element == EL_SELF) return vm->self_id;
    if (element >= 0 && (element & EL_FOUND)) {
        const uint8_t *p = at(vm, (uint32_t)(element - EL_FOUND), MUI_MAX_SCRIPT_ID);
        return p && memchr(p, 0, MUI_MAX_SCRIPT_ID) ? (const char *)p : "";
    }
    if (element >= 0 && (element & MUI_SC_COPY)) return copy_id(vm, element);
    return name_at(vm, (uint32_t)element);
}

static mui_sc_status_t run(mui_sc_vm_t *vm, unsigned func)
{
    frame_t frames[MUI_MAX_CALL_DEPTH];
    int32_t *s = vm->stack;
    uint32_t pc = 0, fp = 0, steps = vm->hooks.step_limit ? vm->hooks.step_limit : 1000000u;
    unsigned depth = 0, sp = vm->sp, call = func;
    uint32_t addr;
    uint8_t *p;
    int32_t a, b;
    const uint8_t *code = vm->code;                     /* of the root, or of the screen */
    uint32_t code_size = vm->code_size, lit_size = vm->lit_size;
    bool in_screen = false;

#define TRAP(e)     do { vm->fault_at = pc; return (e); } while (0)
#define NEED(n)     do { if (sp < (unsigned)(n)) TRAP(MUI_SC_E_CODE); } while (0)
#define PUSH(v)     do { int32_t v_ = (int32_t)(v); if (sp >= MUI_MAX_VALUES) TRAP(MUI_SC_E_STACK); s[sp++] = v_; } while (0)
#define OPERAND(n)  do { if (pc + (n) > code_size) TRAP(MUI_SC_E_CODE); pc += (n); } while (0)
#define U8          (code[pc - 1])
#define U16         (rd16(code + pc - 2))
#define SEGMENT(s)  do { in_screen = (s); \
                         code = in_screen ? vm->screen_code : vm->code; \
                         code_size = in_screen ? vm->screen_code_size : vm->code_size; \
                         lit_size = in_screen ? vm->screen_lit_size : vm->lit_size; } while (0)
#define MEM(a_, n_) do { p = at(vm, (uint32_t)(a_), (uint32_t)(n_)); if (!p) TRAP(MUI_SC_E_INDEX); } while (0)

enter:
    {
        if (call >= vm->nfuncs) TRAP(MUI_SC_E_CODE);
        const uint8_t *f = vm->funcs + call * MUI_SC_FUNC;
        uint32_t size = rd16(f + 12), argc = f[14];
        if (depth >= MUI_MAX_CALL_DEPTH || size > vm->mem_size - vm->top) TRAP(MUI_SC_E_STACK);
        if (argc * 4u > size || sp < argc) TRAP(MUI_SC_E_CODE);
        if (f[15] && (f[15] != vm->screen || !vm->screen_code)) TRAP(MUI_SC_E_CODE);
        frames[depth].pc = pc;
        frames[depth].fp = fp;
        frames[depth].top = vm->top;
        frames[depth].screen = in_screen;
        depth++;
        SEGMENT(f[15] != 0);
        fp = vm->top;
        vm->top += size;
        memset(vm->mem + fp, 0, size);
        sp -= argc;
        memcpy(vm->mem + fp, s + sp, argc * 4u);       /* a char reads the low byte: little-endian */
        pc = rd32(f + 8);
    }

    for (;;) {
        if (!steps--) TRAP(MUI_SC_E_STEPS);
        if (pc >= code_size) TRAP(MUI_SC_E_CODE);
        uint8_t op = code[pc++];
        switch (op) {
        case OP_LINE:   OPERAND(2); vm->fault_line = U16; break;
        case OP_PUSH8:  OPERAND(1); PUSH((int8_t)U8); break;
        case OP_PUSH32: OPERAND(4); PUSH(rd32(code + pc - 4)); break;
        case OP_ADDG:   OPERAND(2); PUSH(U16); break;
        case OP_ADDG32: OPERAND(4); PUSH(rd32(code + pc - 4)); break;
        case OP_ADDL:   OPERAND(2); PUSH(fp + U16); break;
        case OP_LD1:    NEED(1); MEM(s[sp - 1], 1); s[sp - 1] = *p; break;
        case OP_LD4:    NEED(1); MEM(s[sp - 1], 4); memcpy(&s[sp - 1], p, 4); break;
        case OP_ST1:    NEED(2); MEM(s[sp - 2], 1); *p = (uint8_t)s[sp - 1]; s[sp - 2] = *p; sp--; break;
        case OP_ST4:    NEED(2); MEM(s[sp - 2], 4); memcpy(p, &s[sp - 1], 4); s[sp - 2] = s[sp - 1]; sp--; break;
        case OP_LDREF:  OPERAND(2); MEM(fp + U16, 8); memcpy(&a, p, 4); memcpy(&b, p + 4, 4); PUSH(a); PUSH(b); break;
        case OP_STREF:  OPERAND(2); NEED(2); MEM(fp + U16, 8); memcpy(p, &s[sp - 2], 8); sp -= 2; break;
        case OP_INDEX:
            OPERAND(1); NEED(3);
            if ((uint32_t)s[sp - 1] >= (uint32_t)s[sp - 2]) TRAP(MUI_SC_E_INDEX);
            s[sp - 3] = (int32_t)((uint32_t)s[sp - 3] + (uint32_t)s[sp - 1] * U8);
            sp -= 2;
            break;
        case OP_INDEXW:
            OPERAND(2); NEED(3);
            if ((uint32_t)s[sp - 1] >= (uint32_t)s[sp - 2]) TRAP(MUI_SC_E_INDEX);
            s[sp - 3] = (int32_t)((uint32_t)s[sp - 3] + (uint32_t)s[sp - 1] * U16);
            sp -= 2;
            break;
        case OP_COPY: {
            OPERAND(2); NEED(2);
            uint32_t n = U16;
            MEM(s[sp - 2], n);
            uint8_t *to = p;
            MEM(s[sp - 1], n);
            memmove(to, p, n);
            sp--;
            break;
        }
        case OP_LEN:    NEED(2); s[sp - 2] = s[sp - 1]; sp--; break;
        case OP_ALLOCA: {
            OPERAND(1); NEED(1);
            uint32_t n = (uint32_t)s[sp - 1], es = U8;          /* a negative length is a huge one */
            if (!es || n > (vm->mem_size - vm->top) / es) TRAP(MUI_SC_E_STACK);
            uint32_t bytes = (n * es + 3u) & ~3u;
            if (bytes > vm->mem_size - vm->top) TRAP(MUI_SC_E_STACK);
            memset(vm->mem + vm->top, 0, bytes);
            s[sp - 1] = (int32_t)vm->top;
            vm->top += bytes;
            PUSH(n);
            break;
        }
        case OP_MARK:   OPERAND(2); MEM(fp + U16, 4); memcpy(p, &vm->top, 4); break;
        case OP_RESET:
            OPERAND(2); MEM(fp + U16, 4); memcpy(&addr, p, 4);
            if (addr < fp || addr > vm->top) TRAP(MUI_SC_E_CODE);
            vm->top = addr;
            break;
        case OP_ZERO:   NEED(2); MEM(s[sp - 2], s[sp - 1]); memset(p, 0, (uint32_t)s[sp - 1]); sp -= 2; break;
        case OP_STRINIT: {
            OPERAND(10);
            uint32_t n = U16, off = rd32(code + pc - 6);
            MEM(rd32(code + pc - 10), n);
            if (off > lit_size || n > lit_size - off) TRAP(MUI_SC_E_CODE);
            memcpy(p, code + code_size + off, n);
            break;
        }
        case OP_DUP:    NEED(1); PUSH(s[sp - 1]); break;
        case OP_DROP:   NEED(1); sp--; break;
        case OP_NEG:    NEED(1); s[sp - 1] = (int32_t)(0u - (uint32_t)s[sp - 1]); break;
        case OP_BNOT:   NEED(1); s[sp - 1] = ~s[sp - 1]; break;
        case OP_NOT:    NEED(1); s[sp - 1] = !s[sp - 1]; break;
        case OP_BOOL:   NEED(1); s[sp - 1] = s[sp - 1] != 0; break;
        case OP_CHAR:   NEED(1); s[sp - 1] &= 255; break;
        case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV: case OP_MOD:
        case OP_AND: case OP_OR: case OP_XOR: case OP_SHL: case OP_SHR:
        case OP_EQ: case OP_NE: case OP_LT: case OP_LE: case OP_GT: case OP_GE: {
            NEED(2);
            a = s[sp - 2];
            b = s[sp - 1];
            uint32_t x = (uint32_t)a, y = (uint32_t)b, r;       /* unsigned, so overflow wraps */
            switch (op) {
            case OP_ADD: r = x + y; break;
            case OP_SUB: r = x - y; break;
            case OP_MUL: r = x * y; break;
            case OP_DIV: if (!b) TRAP(MUI_SC_E_DIVIDE); r = b == -1 ? 0u - x : (uint32_t)(a / b); break;
            case OP_MOD: if (!b) TRAP(MUI_SC_E_DIVIDE); r = b == -1 ? 0u : (uint32_t)(a % b); break;
            case OP_AND: r = x & y; break;
            case OP_OR:  r = x | y; break;
            case OP_XOR: r = x ^ y; break;
            case OP_SHL: r = x << (y & 31u); break;
            case OP_SHR: r = (uint32_t)(a >> (y & 31u)); break;
            case OP_EQ:  r = a == b; break;
            case OP_NE:  r = a != b; break;
            case OP_LT:  r = a < b; break;
            case OP_LE:  r = a <= b; break;
            case OP_GT:  r = a > b; break;
            default:     r = a >= b; break;
            }
            s[sp - 2] = (int32_t)r;
            sp--;
            break;
        }
#if MUI_USE_FLOAT
        case OP_FNEG:   NEED(1); s[sp - 1] = as_int(-as_float(s[sp - 1])); break;
        case OP_I2F:    NEED(1); s[sp - 1] = as_int((float)s[sp - 1]); break;
        case OP_I2F1:   NEED(2); s[sp - 2] = as_int((float)s[sp - 2]); break;
        case OP_F2I: {
            NEED(1);
            const uint32_t size = (uint32_t)s[sp - 1] & INT32_MAX;      /* out of range stops at the limit; NaN is 0 */
            s[sp - 1] = size > F_INF ? 0 : size < F_2_31 ? (int32_t)as_float(s[sp - 1]) : s[sp - 1] < 0 ? INT32_MIN : INT32_MAX;
            break;
        }
        case OP_FADD: case OP_FSUB: case OP_FMUL: case OP_FDIV:
        case OP_FEQ: case OP_FNE: case OP_FLT: case OP_FLE: case OP_FGT: case OP_FGE: {
            NEED(2);
            float x = as_float(s[sp - 2]), y = as_float(s[sp - 1]);
            int32_t r;
            switch (op) {
            case OP_FADD: r = as_int(x + y); break;
            case OP_FSUB:       /* a + -b, but a NaN keeps its sign, as in a real subtraction */
                if (((uint32_t)s[sp - 1] & INT32_MAX) <= F_INF) y = as_float(NEGATE(s[sp - 1]));
                r = as_int(x + y);
                break;
            case OP_FMUL: r = as_int(x * y); break;
            case OP_FDIV: r = as_int(x / y); break;
            default: r = k_float_compare[op - OP_FEQ] >> float_order(s[sp - 2], s[sp - 1]) & 1; break;
            }
            s[sp - 2] = r;
            sp--;
            break;
        }
#endif
        case OP_JMP: case OP_JZ: case OP_JNZ:
            OPERAND(2);
            if (op != OP_JMP) {
                NEED(1);
                sp--;
                if ((s[sp] != 0) != (op == OP_JNZ)) break;
            }
            pc = (uint32_t)((int32_t)pc + (int16_t)U16);        /* checked at the next fetch */
            break;
        case OP_CALL:   OPERAND(2); call = U16; goto enter;
        case OP_BOARD: {
            OPERAND(3);
            unsigned n = rd16(code + pc - 3), argc = U8;
            if (n >= vm->nboards || argc > MUI_SC_PARAMS) TRAP(MUI_SC_E_CODE);
            NEED(argc);
            const char *name = name_at(vm, rd32(vm->boards_tab + n * MUI_SC_BOARD));
            const mui_sc_board_t *fn = NULL;
            for (size_t i = 0; i < vm->board_count && !fn; i++)     /* mui_sc_init() checked that it exists */
                if (!strcmp(vm->boards[i]->name, name)) fn = vm->boards[i];
            if (!fn) TRAP(MUI_SC_E_BOARD);
            mui_sc_value_t args[MUI_SC_PARAMS];
            sp -= argc;
            memcpy(args, s + sp, argc * sizeof args[0]);
            mui_sc_value_t r = fn->fn(vm, args, vm->hooks.user);
            if (name_at(vm, rd32(vm->boards_tab + n * MUI_SC_BOARD + 4))[0] != 'v') PUSH(r.i);
            break;
        }
        case OP_RET: case OP_RETV:
            depth--;
            vm->top = frames[depth].top;
            fp = frames[depth].fp;
            pc = frames[depth].pc;
            SEGMENT(frames[depth].screen);
            if (!depth) { vm->sp = (uint16_t)sp; return MUI_SC_OK; }
            break;
#if MUI_USE_STRINGS
        case OP_PRINTI: case OP_PRINTF: {
            NEED(1);
            sp--;
            if (!vm->hooks.print) break;
            char text[24];
#if MUI_USE_FLOAT
            if (op == OP_PRINTF) { float_text(text, s[sp], 3, true); vm->hooks.print(text, vm->hooks.user); break; }
#endif
            if (s[sp] < 0) { text[0] = '-'; number_text(text + 1, 0u - (uint32_t)s[sp]); }
            else number_text(text, (uint32_t)s[sp]);
            vm->hooks.print(text, vm->hooks.user);
            break;
        }
        case OP_PARSEINT: {
            NEED(2);
            uint32_t cap = (uint32_t)s[sp - 1];
            MEM(s[sp - 2], cap);
            sp -= 2;
            PUSH(parse_int(p, cap));
            break;
        }
        case OP_PRINTS: case OP_STRLEN: {
            NEED(2);
            uint32_t cap = (uint32_t)s[sp - 1];
            MEM(s[sp - 2], cap);
            uint32_t n = str_len(p, cap);
            sp -= 2;
            if (op == OP_STRLEN) { PUSH(n); break; }
            if (vm->hooks.print) {
                char text[96];                                  /* a longer string is cut */
                if (n >= sizeof text) n = sizeof text - 1;
                memcpy(text, p, n);
                text[n] = 0;
                vm->hooks.print(text, vm->hooks.user);
            }
            break;
        }
        case OP_STRCMP: case OP_STRCPY: case OP_STRCAT: {
            NEED(4);
            uint32_t dc = (uint32_t)s[sp - 3], sc = (uint32_t)s[sp - 1];
            MEM(s[sp - 4], dc);
            uint8_t *d = p;
            MEM(s[sp - 2], sc);
            uint32_t n = str_len(p, sc);
            sp -= 4;
            if (op == OP_STRCMP) {
                uint32_t m = str_len(d, dc);
                int c = memcmp(d, p, m < n ? m : n);
                PUSH(c ? (c > 0 ? 1 : -1) : (m > n) - (m < n));
            } else if (dc) {
                uint32_t start = op == OP_STRCAT ? str_len(d, dc) : 0;
                if (start >= dc) start = dc - 1;
                if (n > dc - 1 - start) n = dc - 1 - start;
                memmove(d + start, p, n);
                d[start + n] = 0;
            }
            break;
        }
#endif
        case OP_EGET: case OP_ESET: {
            OPERAND(1);
            unsigned prop = U8, used = op == OP_ESET ? 2u : 1u;
            NEED(used);
            if (prop >= PR_TEXT) TRAP(MUI_SC_E_CODE);
            const char *id = id_of(vm, s[sp - used]), *text = NULL;
            int32_t n = op == OP_ESET ? s[sp - 1] : 0;
            if (op == OP_ESET ? !vm->hooks.set || !vm->hooks.set(id, prop_name[prop], n, NULL, vm->hooks.user)
                              : !vm->hooks.get || !vm->hooks.get(id, prop_name[prop], &n, &text, vm->hooks.user))
                TRAP(MUI_SC_E_ELEMENT);
            sp -= used - 1;
            s[sp - 1] = n;
            break;
        }
        case OP_EGETS: case OP_ESETS: {
            NEED(3);
            uint32_t cap = (uint32_t)s[sp - 1];
            MEM(s[sp - 2], cap);
            const char *id = id_of(vm, s[sp - 3]), *text = NULL;
            int32_t n = 0;
            sp -= 3;
            if (op == OP_EGETS) {
                if (!vm->hooks.get || !vm->hooks.get(id, prop_name[PR_TEXT], &n, &text, vm->hooks.user) || !text)
                    TRAP(MUI_SC_E_ELEMENT);
                uint32_t len = 0;
                while (len + 1 < cap && text[len]) len++;
                if (cap) { memmove(p, text, len); p[len] = 0; }
            } else {
                char copy[MUI_MAX_SCRIPT_TEXT];
                uint32_t len = str_len(p, cap);
                if (len >= sizeof copy) len = sizeof copy - 1;
                memcpy(copy, p, len);
                copy[len] = 0;
                if (!vm->hooks.set || !vm->hooks.set(id, prop_name[PR_TEXT], 0, copy, vm->hooks.user))
                    TRAP(MUI_SC_E_ELEMENT);
            }
            break;
        }
#if MUI_USE_STRINGS
        case OP_FMT: {
            OPERAND(2); NEED(3);
            uint32_t cap = (uint32_t)s[sp - 2];
            MEM(s[sp - 3], cap);
            char text[24];
            format_number(text, code[pc - 2], code[pc - 1], s[sp - 1]);
            sp -= 3;
            if (!cap) break;
            uint32_t start = str_len(p, cap), len = (uint32_t)strlen(text);
            if (start >= cap) start = cap - 1;
            if (len > cap - 1 - start) len = cap - 1 - start;
            memcpy(p + start, text, len);
            p[start + len] = 0;
            break;
        }
#endif
#if MUI_USE_ASSETS
        case OP_ASSET: {
            OPERAND(3);
            unsigned what = code[pc - 3], size = U16;
            if (what == AS_FIND) {
                NEED(1);
                const char *name = name_at(vm, (uint32_t)s[sp - 1]);
                s[sp - 1] = vm->hooks.asset_find ? vm->hooks.asset_find(name, vm->hooks.user) : 0;
                break;
            }
            unsigned cells = what == AS_SIZE ? 1u : what == AS_GET ? 2u : 4u;
            NEED(cells);
            int32_t *args = s + sp - cells;
            int32_t total = vm->hooks.asset_size ? vm->hooks.asset_size(args[0], vm->hooks.user) : -1;
            if (what == AS_SIZE) { args[0] = total; break; }
            /* the bytes of the asset from the offset on, and none for a bad handle or offset */
            uint32_t offset = (uint32_t)args[1];
            uint32_t left = total >= 0 && args[1] >= 0 && args[1] <= total ? (uint32_t)(total - args[1]) : 0;
            if (what == AS_GET) {
                uint8_t raw[4] = { 0, 0, 0, 0 };
                unsigned width = size & 7u;
                if (width > 4u) TRAP(MUI_SC_E_CODE);
                bool got = left >= width && vm->hooks.asset_read &&
                           vm->hooks.asset_read(args[0], offset, raw, width, vm->hooks.user);
                uint32_t value = got ? rd32(raw) : 0;
                if (got && (size & 8u)) value = width == 1 ? (uint32_t)(int32_t)(int8_t)raw[0]
                                                           : (uint32_t)(int32_t)(int16_t)rd16(raw);
                sp -= 1;
                args[0] = (int32_t)value;
                break;
            }
            uint32_t count = (uint32_t)args[3], bytes, result;
            if (!size || count > vm->mem_size / size) TRAP(MUI_SC_E_INDEX);
            MEM(args[2], count * size);
            if (what == AS_TEXT) {
                bytes = !count ? 0 : left < count - 1 ? left : count - 1;
                result = bytes;
            } else {
                result = left / size < count ? left / size : count;
                bytes = result * size;
            }
            if (bytes && !(vm->hooks.asset_read && vm->hooks.asset_read(args[0], offset, p, bytes, vm->hooks.user)))
                bytes = result = 0;
            if (what == AS_TEXT && count) p[bytes] = 0;
            sp -= 3;
            args[0] = (int32_t)result;
            break;
        }
#endif
        case OP_SYS: {
            OPERAND(1);
            unsigned what = U8;
            if (what >= MUI_SC_SYS_COUNT) TRAP(MUI_SC_E_CODE);
            const char *args = sys_args[what], *texts[2] = { "", "" };
            unsigned cells = 0, nt = 0, nn = 0;
            for (const char *k = args + 1; *k; k++) cells += *k == 's' ? 2u : 1u;
            NEED(cells);
            sp -= cells;
            const int32_t *v = s + sp;
            int32_t numbers[3] = { 0, 0, 0 }, result = 0;
            uint8_t *keep = NULL;
            bool null = false;
            for (const char *k = args + 1; *k; k++, v++) {
                if (*k == 'i') numbers[nn++] = *v;
                else if (*k == 'f') texts[nt++] = name_at(vm, (uint32_t)*v);
                else if (*k == 'e') { null = null || *v == MUI_SC_NULL; texts[nt++] = id_of(vm, *v); }
                else if (*k == 'a') { MEM(*v, MUI_MAX_SCRIPT_ID); keep = p; }
                else {                                          /* a string needs its final zero */
                    MEM(v[0], v[1]);
                    if (!memchr(p, 0, (uint32_t)v[1])) TRAP(MUI_SC_E_INDEX);
                    texts[nt++] = (const char *)p;
                    v++;
                }
            }
            if (what == MUI_SC_SYS_SOURCE) { keep[0] = 0; texts[0] = (const char *)keep; }   /* the host fills it */
            if (!(what == MUI_SC_SYS_IS && null)) {
                if (keep && strlen(texts[0]) >= MUI_MAX_SCRIPT_ID) result = 0;
                else if (!vm->hooks.sys || !vm->hooks.sys(what, numbers, texts, &result, vm->hooks.user))
                    TRAP(MUI_SC_E_ELEMENT);
            }
            if (what == MUI_SC_SYS_FIND) {
                if (result) { memmove(keep, texts[0], strlen(texts[0]) + 1); result = EL_FOUND + (int32_t)(keep - vm->mem); }
                else result = MUI_SC_NULL;
            } else if (what == MUI_SC_SYS_SOURCE) {
                keep[MUI_MAX_SCRIPT_ID - 1] = 0;
                result = result && keep[0] ? EL_FOUND + (int32_t)(keep - vm->mem) : MUI_SC_NULL;
            } else if (what == MUI_SC_SYS_IS) {
                result = result ? s[sp] : MUI_SC_NULL;
            }
            if (args[0] != 'v') PUSH(result);
            break;
        }
#if MUI_USE_TEMPLATES
        case OP_NEW: {
            OPERAND(2);
            const uint32_t name = U16;
            NEED(1);
            const char *texts[4] = { id_of(vm, s[sp - 1]), name_at(vm, name), "", "" };
            const int32_t numbers[3] = { 0, 0, 0 };
            int32_t result = 0;
            if (s[sp - 1] == MUI_SC_NULL || !vm->hooks.sys || !vm->hooks.sys(MUI_SC_SYS_ADD, numbers, texts, &result, vm->hooks.user))
                TRAP(MUI_SC_E_ELEMENT);
            s[sp - 1] = result > 0 && result < 0x1000 ? MUI_SC_COPY | (result << 16) | MUI_SC_WHOLE : MUI_SC_NULL;
            break;
        }
        case OP_PART: {
            OPERAND(2);
            const uint32_t name = U16;
            NEED(1);
            if (s[sp - 1] < 0 || (s[sp - 1] & (MUI_SC_COPY | EL_FOUND | EL_SELF)) != MUI_SC_COPY) TRAP(MUI_SC_E_ELEMENT);
            s[sp - 1] = (s[sp - 1] & ~0xFFFF) | (int32_t)name;
            break;
        }
        case OP_HERE: {
            OPERAND(2);
            const uint32_t name = U16;
            const char *texts[4] = { "", "", "", "" };
            const int32_t numbers[3] = { 0, 0, 0 };
            int32_t result = 0;
            if (!vm->hooks.sys || !vm->hooks.sys(MUI_SC_SYS_COPY, numbers, texts, &result, vm->hooks.user) ||
                result <= 0 || result >= 0x1000)
                TRAP(MUI_SC_E_ELEMENT);
            PUSH(MUI_SC_COPY | (result << 16) | (int32_t)name);
            break;
        }
#endif
        default:
            TRAP(MUI_SC_E_CODE);
        }
    }
}

static uint32_t checksum(mui_sc_vm_t *vm, unsigned i)
{
    const uint8_t *e = vm->persists + i * MUI_SC_PERSIST;
    return crc32(vm->mem + rd32(e + 4), rd32(e + 8));
}

/* The last checksum of each persist variable sits after the globals */
static void persist_save(mui_sc_vm_t *vm)
{
    for (unsigned i = 0; i < vm->npersists; i++) {
        uint8_t *slot = vm->mem + vm->globals + 4u * i;
        uint32_t old, now = checksum(vm, i);
        memcpy(&old, slot, 4);
        if (old == now) continue;
        memcpy(slot, &now, 4);
        const uint8_t *e = vm->persists + i * MUI_SC_PERSIST;
        if (vm->hooks.save) vm->hooks.save(rd32(e), vm->mem + rd32(e + 4), rd32(e + 8), vm->hooks.user);
    }
}

static mui_sc_status_t start(mui_sc_vm_t *vm, unsigned func)
{
    uint32_t top = vm->top;
    vm->fault_line = 0;
    vm->running = true;
    vm->runs++;
    mui_sc_status_t status = run(vm, func);
    vm->running = false;
    if (status != MUI_SC_OK) {      /* drop what the trapped call left */
        vm->top = top;
        vm->sp = 0;
    }
    vm->status = status;
    return status;
}

static const uint8_t *screen_entry(const mui_sc_vm_t *vm, unsigned i) { return vm->screens_tab + i * MUI_SC_SCREEN; }

/* Runs the current screen's function with this name, if it has one */
static mui_sc_status_t run_named(mui_sc_vm_t *vm, const char *name)
{
    mui_sc_status_t status = MUI_SC_OK;
    for (unsigned i = 1; vm->screen_code && i < vm->nfuncs && status == MUI_SC_OK; i++) {
        const uint8_t *f = vm->funcs + i * MUI_SC_FUNC;
        if (f[15] != vm->screen || strcmp(name_at(vm, rd32(f)), name)) continue;
        vm->sp = 0;
        status = start(vm, i);
        persist_save(vm);
    }
    return status;
}

mui_sc_status_t mui_sc_enter(mui_sc_vm_t *vm, unsigned screen)
{
    if (vm->running) return MUI_SC_E_BUSY;
    const mui_sc_status_t left = run_named(vm, "on_close");     /* a failure doesn't keep the screen */
    vm->screen = 0;
    vm->screen_code = NULL;
    if (screen > 255u) return MUI_SC_E_NAME;
    for (unsigned i = 0; screen && i < vm->nscreens; i++) {
        const uint8_t *e = screen_entry(vm, i);
        if (e[0] != screen) continue;
        uint32_t off = rd32(e + 4), code = rd32(e + 8), lit = rd32(e + 12), size = code + lit;
        if (size < code) return MUI_SC_E_IMAGE;
        const uint8_t *base;
        if (vm->hooks.screen) {
            base = (const uint8_t *)vm->hooks.screen(screen, size, vm->hooks.user);
            if (!base) return MUI_SC_E_IMAGE;
        } else if (vm->hooks.read) {
            if (!vm->hooks.code || size > vm->hooks.code_size) return MUI_SC_E_MEMORY;
            if (!vm->hooks.read(off, vm->hooks.code, size, vm->hooks.user)) return MUI_SC_E_IMAGE;
            base = (const uint8_t *)vm->hooks.code;
        } else {
            if (off > vm->image_size || size > vm->image_size - off) return MUI_SC_E_IMAGE;
            base = vm->image + off;
        }
        if (crc32(base, size) != rd32(e + 16)) return MUI_SC_E_IMAGE;
        vm->screen_code = base;
        vm->screen_code_size = code;
        vm->screen_lit_size = lit;
        break;
    }
    vm->screen = (uint8_t)screen;           /* a screen with no script has no code to load */
    mui_sc_status_t status = run_named(vm, "@enter");
    if (status == MUI_SC_OK) status = run_named(vm, "on_open");
    return status != MUI_SC_OK ? status : left;
}

mui_sc_status_t mui_sc_bindings(mui_sc_vm_t *vm)
{
    mui_sc_status_t status = MUI_SC_OK;
    if (vm->running) return MUI_SC_E_BUSY;
    for (unsigned i = 1; vm->screen_code && i < vm->nfuncs && status == MUI_SC_OK; i++) {
        const uint8_t *f = vm->funcs + i * MUI_SC_FUNC;
        if (f[15] != vm->screen || strcmp(name_at(vm, rd32(f)), "@bind")) continue;
        vm->sp = 0;
        status = start(vm, i);
        persist_save(vm);
    }
    return status;
}

/* The next parameter of a signature: its letter, or '{' for a struct, the bytes
 * of one value, and whether the firmware passes it as data. Returns NULL if the
 * signature is wrong. */
static const char *parameter(const char *p, char *letter, uint32_t *size, bool *array)
{
    *letter = *p;
    *size = *p == 'c' || *p == 'b' ? 1 : 4;
    if (*p == '{') {
        *size = 0;
        for (int i = 1; i <= 12; i++) {
            char h = p[i];
            if (!((h >= '0' && h <= '9') || (h >= 'a' && h <= 'f'))) return NULL;
            if (i > 8) *size = *size * 16u + (uint32_t)(h <= '9' ? h - '0' : h - 'a' + 10);
        }
        if (p[13] != '}' || !*size) return NULL;
        p += 13;
    } else if (!strchr("ifbce", *p)) {
        return NULL;            /* a pointer to a number can't come from C */
    }
    p++;
    *array = *p == '[';
    return *array ? p + 1 : p;
}

/* Puts the arguments on the stack, and copies the data above the frames */
static mui_sc_status_t arguments(mui_sc_vm_t *vm, const char *signature, const mui_sc_value_t *args, const mui_sc_data_t *data)
{
    vm->sp = 0;
    for (const char *p = signature + 1; *p;) {
        char letter;
        uint32_t size;
        bool array;
        p = parameter(p, &letter, &size, &array);
        if (!p || vm->sp + 2u > MUI_MAX_VALUES) return MUI_SC_E_NAME;
        if (!array && letter != '{') {
            if (!args) return MUI_SC_E_NAME;
            vm->stack[vm->sp++] = (args++)->i;
            continue;
        }
        if (!data) return MUI_SC_E_NAME;
        const mui_sc_data_t *d = data++;
        size_t count = !d->data ? 0 : array ? d->count : 1;
        uint32_t room = vm->mem_size - vm->top;
        if (count > room / size) return MUI_SC_E_STACK;
        uint32_t bytes = ((uint32_t)count * size + 3u) & ~3u;
        if (bytes > room) return MUI_SC_E_STACK;
        if (count) memcpy(vm->mem + vm->top, d->data, count * size);
        vm->stack[vm->sp++] = !array && !d->data ? MUI_SC_NULL : (int32_t)vm->top;
        if (array) vm->stack[vm->sp++] = (int32_t)count;
        vm->top += bytes;
    }
    return MUI_SC_OK;
}

mui_sc_status_t mui_sc_event(mui_sc_vm_t *vm, const char *name, const char *signature, const mui_sc_value_t *args,
                             const mui_sc_data_t *data, mui_sc_value_t *result)
{
    mui_sc_status_t found = MUI_SC_E_NAME;
    if (vm->running) return MUI_SC_E_BUSY;
    if (name[0] == '@') return found;
    /* the root's functions come first in the table */
    for (unsigned i = 1; i < vm->nfuncs; i++) {
        const uint8_t *f = vm->funcs + i * MUI_SC_FUNC;
        if ((f[15] && (f[15] != vm->screen || !vm->screen_code)) || strcmp(name_at(vm, rd32(f)), name)) continue;
        if (strcmp(name_at(vm, rd32(f + 4)), signature)) return MUI_SC_E_NAME;
        uint32_t top = vm->top;
        mui_sc_status_t status = arguments(vm, signature, args, data);    /* each function gets its own copy */
        if (status == MUI_SC_OK && vm->sp != f[14]) status = MUI_SC_E_NAME;
        if (status == MUI_SC_OK) {
            status = start(vm, i);
            if (status == MUI_SC_OK && result) result->i = signature[0] != 'v' && vm->sp ? vm->stack[vm->sp - 1] : 0;
            persist_save(vm);
        }
        vm->top = top;
        vm->sp = 0;
        if (status != MUI_SC_OK) return status;
        found = MUI_SC_OK;
    }
    return found;
}

mui_sc_status_t mui_sc_call(mui_sc_vm_t *vm, const char *name, const char *signature,
                            const mui_sc_value_t *args, mui_sc_value_t *result)
{
    return mui_sc_event(vm, name, signature, args, NULL, result);
}

const char *mui_sc_signature(const mui_sc_vm_t *vm, const char *name)
{
    const char *found = NULL;
    for (unsigned i = 1; name[0] != '@' && i < vm->nfuncs; i++) {
        const uint8_t *f = vm->funcs + i * MUI_SC_FUNC;
        if ((f[15] && (f[15] != vm->screen || !vm->screen_code)) || strcmp(name_at(vm, rd32(f)), name)) continue;
        found = name_at(vm, rd32(f + 4));       /* the screen's comes last, and wins */
    }
    return found;
}

bool mui_sc_element(mui_sc_vm_t *vm, const char *id, mui_sc_value_t *value)
{
    uint32_t size = vm->nfuncs ? rd32(vm->image + 20) : 0;
    for (uint32_t off = 0; off < size; off += (uint32_t)strlen(name_at(vm, off)) + 1u)
        if (!strcmp(name_at(vm, off), id)) {
            value->i = (int32_t)off;
            return true;
        }
    if (strlen(id) >= MUI_MAX_SCRIPT_ID) return false;
    strcpy(vm->self_id, id);
    value->i = EL_SELF;
    return true;
}

uint32_t mui_sc_resident_size(const uint8_t *header)
{
    if (memcmp(header, "MUSC", 4) || header[4] != MUI_SC_VERSION) return 0;
    uint32_t size = rd32(header + 24);
    return size >= MUI_SC_HEADER ? size : 0;
}

/* Where the table of screens starts */
uint32_t mui_sc_screens_offset(const uint8_t *image)
{
    return MUI_SC_HEADER + (uint32_t)rd16(image + 6) * MUI_SC_FUNC + (uint32_t)rd16(image + 8) * MUI_SC_BOARD +
           (uint32_t)rd16(image + 10) * MUI_SC_PERSIST;
}

uint32_t mui_sc_memory_size(const uint8_t *header, uint32_t extra)
{
    if (!mui_sc_resident_size(header)) return 0;
    const uint32_t globals = rd32(header + 12), stack = rd32(header + 40);
    if (globals > INT32_MAX / 4) return 0;
    /* the variables, a checksum for each `persist` one, and the stack; never 0 */
    uint32_t n = ((globals + 4u * rd16(header + 10) + 3u) & ~3u) + (stack & MUI_SC_STACK_MASK);
    if (stack & MUI_SC_STACK_GROWS) n += (extra ? extra : 256u) & MUI_SC_STACK_MASK;
    return n ? n : 4u;
}

uint32_t mui_sc_code_buffer_size(const uint8_t *resident)
{
    uint32_t most = 0, size = mui_sc_resident_size(resident);
    size_t at = size ? mui_sc_screens_offset(resident) : 0;
    for (unsigned i = 0; size && i < rd16(resident + 36) && at + MUI_SC_SCREEN <= size; i++, at += MUI_SC_SCREEN) {
        uint32_t n = rd32(resident + at + 8) + rd32(resident + at + 12);
        if (n > most) most = n;
    }
    return most;
}

bool mui_sc_part(const uint8_t *image, size_t size, unsigned screen, const uint8_t **part, uint32_t *len)
{
    uint32_t resident = size >= MUI_SC_HEADER ? mui_sc_resident_size(image) : 0;
    if (!resident || resident > size) return false;
    if (!screen) {
        *part = image;
        *len = resident;
        return true;
    }
    size_t at = mui_sc_screens_offset(image);
    for (unsigned i = 0; i < rd16(image + 36) && at + MUI_SC_SCREEN <= resident; i++, at += MUI_SC_SCREEN) {
        if (image[at] != screen) continue;
        uint32_t off = rd32(image + at + 4), code = rd32(image + at + 8), lit = rd32(image + at + 12);
        if (off > size || code > size - off || lit > size - off - code) return false;
        *part = image + off;
        *len = code + lit;
        return true;
    }
    return false;
}

mui_sc_status_t mui_sc_init(mui_sc_vm_t *vm, const uint8_t *image, size_t size, void *memory, size_t memory_size,
                            const mui_sc_board_t *const *boards, size_t board_count, const mui_sc_hooks_t *hooks)
{
    memset(vm, 0, sizeof *vm);
    if (size < MUI_SC_HEADER) return MUI_SC_E_IMAGE;
    uint32_t resident = mui_sc_resident_size(image);
    if (!resident || resident > size) return MUI_SC_E_IMAGE;
#if !MUI_USE_FLOAT
    if (image[5] & MUI_SC_NEEDS_FLOAT) return MUI_SC_E_FLOAT;
#endif
    vm->image = image;
    vm->image_size = size > UINT32_MAX ? UINT32_MAX : (uint32_t)size;
    if (hooks) vm->hooks = *hooks;
    vm->mem = (uint8_t *)memory;
    vm->mem_size = memory_size > INT32_MAX ? INT32_MAX : (uint32_t)memory_size;
    vm->nfuncs = rd16(image + 6);
    vm->nboards = rd16(image + 8);
    vm->npersists = rd16(image + 10);
    vm->globals = rd32(image + 12);
    vm->code_size = rd32(image + 16);
    uint32_t names_size = rd32(image + 20);
    vm->lit_size = rd32(image + 32);
    vm->nscreens = rd16(image + 36);
    size_t tables = mui_sc_screens_offset(image) - MUI_SC_HEADER + (size_t)vm->nscreens * MUI_SC_SCREEN;
    size_t left = resident - MUI_SC_HEADER;
    if (tables > left || vm->code_size > left - tables || vm->lit_size > left - tables - vm->code_size ||
        names_size != left - tables - vm->code_size - vm->lit_size) return MUI_SC_E_IMAGE;
    if (!vm->nfuncs || (names_size && image[resident - 1])) return MUI_SC_E_IMAGE;
    if (crc32(image + 32, resident - 32) != rd32(image + 28)) return MUI_SC_E_IMAGE;
    vm->funcs = image + MUI_SC_HEADER;
    vm->boards_tab = vm->funcs + (size_t)vm->nfuncs * MUI_SC_FUNC;
    vm->persists = vm->boards_tab + (size_t)vm->nboards * MUI_SC_BOARD;
    vm->screens_tab = vm->persists + (size_t)vm->npersists * MUI_SC_PERSIST;
    vm->code = vm->screens_tab + (size_t)vm->nscreens * MUI_SC_SCREEN;
    vm->names = vm->code + vm->code_size + vm->lit_size;
    /* an image that is whole in memory must hold every screen: find a cut one now, not on the first visit */
    for (unsigned i = 0; !vm->hooks.read && !vm->hooks.screen && i < vm->nscreens; i++) {
        const uint8_t *e = screen_entry(vm, i);
        uint32_t off = rd32(e + 4), code = rd32(e + 8), lit = rd32(e + 12);
        if (off > vm->image_size || code > vm->image_size - off || lit > vm->image_size - off - code) return MUI_SC_E_IMAGE;
    }

    /* every board function that the script declares must be there, with the same signature */
    for (unsigned i = 0; i < vm->nboards; i++) {
        const char *name = name_at(vm, rd32(vm->boards_tab + i * MUI_SC_BOARD));
        const char *sig = name_at(vm, rd32(vm->boards_tab + i * MUI_SC_BOARD + 4));
        size_t n = 0;
        while (n < board_count && strcmp(boards[n]->name, name)) n++;
        if (n == board_count || strcmp(boards[n]->signature, sig)) return MUI_SC_E_BOARD;
    }
    vm->boards = boards;
    vm->board_count = board_count;

    if (vm->globals > vm->mem_size || 4u * vm->npersists > vm->mem_size - vm->globals) return MUI_SC_E_MEMORY;
    for (unsigned i = 0; i < vm->npersists; i++) {
        const uint8_t *e = vm->persists + i * MUI_SC_PERSIST;
        if (rd32(e + 4) > vm->globals || rd32(e + 8) > vm->globals - rd32(e + 4)) return MUI_SC_E_IMAGE;
    }
    vm->top = (vm->globals + 4u * vm->npersists + 3u) & ~3u;
    if (vm->top > vm->mem_size) return MUI_SC_E_MEMORY;
    memset(vm->mem, 0, vm->top);
    mui_sc_status_t status = start(vm, 0);
    if (status != MUI_SC_OK) return status == MUI_SC_E_STACK ? MUI_SC_E_MEMORY : status;
    for (unsigned i = 0; i < vm->npersists; i++) {
        const uint8_t *e = vm->persists + i * MUI_SC_PERSIST;
        if (vm->hooks.load) vm->hooks.load(rd32(e), vm->mem + rd32(e + 4), rd32(e + 8), vm->hooks.user);
        uint32_t c = checksum(vm, i);
        memcpy(vm->mem + vm->globals + 4u * i, &c, 4);
    }
    return MUI_SC_OK;
}

#endif
