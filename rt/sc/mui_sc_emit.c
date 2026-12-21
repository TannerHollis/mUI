/* SPDX-License-Identifier: Apache-2.0 */
/* The C export. It compiles the source to an image, and then writes each function
 * of the image as a C function: every value of the VM's stack becomes a local
 * variable, so a C compiler can put them in registers. The export therefore does
 * what the VM does, and `test_sc_export.c` checks that. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mui/mui_sc.h"
#include "../src/mui_sc_bc.h"

typedef struct { char *p; size_t n, cap; bool failed; } text_t;

typedef struct {
    const uint8_t *image, *funcs, *boards, *persists, *screens, *code, *names;
    uint32_t nfuncs, nboards, npersists, nscreens, globals, code_size, lit_size, names_size;
    text_t c;
    bool assets;                /* a script reads one */
} emit_t;

static uint32_t rd16(const uint8_t *p) { return (uint32_t)(p[0] | (p[1] << 8)); }
static uint32_t rd32(const uint8_t *p) { return rd16(p) | (rd16(p + 2) << 16); }

static void add(text_t *t, const char *s, size_t n)
{
    if (t->failed) return;
    if (t->n + n + 1 > t->cap) {
        size_t cap = t->cap ? t->cap : 4096;
        while (cap < t->n + n + 1) cap *= 2;
        char *p = (char *)realloc(t->p, cap);
        if (!p) { t->failed = true; return; }
        t->p = p;
        t->cap = cap;
    }
    memcpy(t->p + t->n, s, n);
    t->n += n;
    t->p[t->n] = 0;
}

static void str(text_t *t, const char *s) { add(t, s, strlen(s)); }

static void out(text_t *t, const char *fmt, ...)
{
    char line[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= sizeof line) t->failed = true;
    else add(t, line, (size_t)n);
}

static const char *name_at(const emit_t *e, uint32_t off) { return off < e->names_size ? (const char *)e->names + off : ""; }

static void bytes(text_t *t, const char *name, const char *place, const uint8_t *p, uint32_t n)
{
    out(t, "static %sMUIS_UNUSED const uint8_t %s[%u] = {", place, name, (unsigned)(n ? n : 1));
    for (uint32_t i = 0; i < n; i++) out(t, "%s%u,", i % 24 ? "" : "\n    ", (unsigned)p[i]);
    str(t, n ? "\n};\n" : " 0 };\n");
}

/* ------------------------------------------------------------------ functions */

typedef struct {
    const uint8_t *code;
    uint32_t size;          /* of the code that holds the function */
    unsigned screen;
} segment_t;

static segment_t segment(const emit_t *e, unsigned screen)
{
    segment_t s = { e->code, e->code_size, screen };
    for (uint32_t i = 0; screen && i < e->nscreens; i++) {
        const uint8_t *p = e->screens + i * MUI_SC_SCREEN;
        if (p[0] != screen) continue;
        s.code = e->image + rd32(p + 4);
        s.size = rd32(p + 8);
    }
    return s;
}

static unsigned operand_size(uint8_t op)
{
    switch (op) {
    case OP_LINE: case OP_PUSH32: case OP_ADDG32:
        return op == OP_LINE ? 2 : 4;
    case OP_PUSH8: case OP_INDEX: case OP_ALLOCA: case OP_EGET: case OP_ESET: case OP_SYS: return 1;
    case OP_ADDG: case OP_ADDL: case OP_LDREF: case OP_STREF: case OP_MARK: case OP_RESET:
    case OP_JMP: case OP_JZ: case OP_JNZ: case OP_CALL: return 2;
    case OP_NEW: case OP_PART: case OP_HERE: return 2;
    case OP_BOARD: case OP_ASSET: return 3;
    case OP_FMT: case OP_COPY: case OP_INDEXW: return 2;
    case OP_STRINIT: return 10;
    default: return 0;
    }
}

static const char *const sys_args[MUI_SC_SYS_COUNT] = MUI_SC_SYS_ARGS;

/* The stack cells that the arguments of an `OP_SYS` take */
static int sys_cells(unsigned what)
{
    int n = 0;
    for (const char *k = sys_args[what] + 1; *k; k++) n += *k == 's' ? 2 : 1;
    return n;
}

static bool returns(const emit_t *e, unsigned func) { return name_at(e, rd32(e->funcs + func * MUI_SC_FUNC + 4))[0] != 'v'; }

/* How an instruction changes the depth of the stack */
static int effect(const emit_t *e, const uint8_t *at)
{
    switch (*at) {
    case OP_PUSH8: case OP_PUSH32: case OP_ADDG: case OP_ADDG32: case OP_ADDL: case OP_DUP: case OP_ALLOCA: case OP_HERE: return 1;
    case OP_LDREF: return 2;
    case OP_STREF: case OP_ZERO: case OP_PRINTS: return -2;
    case OP_INDEX: case OP_INDEXW: return -2;
    case OP_COPY: return -1;
    case OP_ST1: case OP_ST4: case OP_LEN: case OP_DROP: case OP_JZ: case OP_JNZ: case OP_STRLEN: case OP_PARSEINT: case OP_ESET:
    case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV: case OP_MOD: case OP_AND: case OP_OR: case OP_XOR:
    case OP_SHL: case OP_SHR: case OP_EQ: case OP_NE: case OP_LT: case OP_LE: case OP_GT: case OP_GE:
    case OP_FADD: case OP_FSUB: case OP_FMUL: case OP_FDIV: case OP_FEQ: case OP_FNE: case OP_FLT: case OP_FLE:
    case OP_FGT: case OP_FGE: case OP_PRINTI: case OP_PRINTF: return -1;
    case OP_STRCMP: case OP_ESETS: case OP_EGETS: case OP_FMT: return -3;
    case OP_STRCPY: case OP_STRCAT: return -4;
    case OP_ASSET:  return at[1] == AS_GET ? -1 : at[1] >= AS_READ ? -3 : 0;
    case OP_SYS:    return (sys_args[at[1]][0] != 'v' ? 1 : 0) - sys_cells(at[1]);
    case OP_CALL: {
        unsigned f = rd16(at + 1);
        return (returns(e, f) ? 1 : 0) - (int)e->funcs[f * MUI_SC_FUNC + 14];
    }
    case OP_BOARD: {
        unsigned n = rd16(at + 1);
        return (name_at(e, rd32(e->boards + n * MUI_SC_BOARD + 4))[0] != 'v' ? 1 : 0) - (int)at[3];
    }
    default: return 0;
    }
}

/* One instruction. `d` is the depth of the stack before it. */
static void instruction(emit_t *e, const segment_t *seg, uint32_t pc, int d)
{
    static const char *const int_op[] = { "add", "sub", "mul", "div", "mod" };
    static const char *const compare[] = { "==", "!=", "<", "<=", ">", ">=" };
    static const char *const float_op[] = { "+", "-", "*", "/" };
    const uint8_t *at = seg->code + pc;
    uint8_t op = *at;
    unsigned u = operand_size(op) >= 2 ? rd16(at + 1) : operand_size(op) ? at[1] : 0;
    int a = d - 2, b = d - 1;                   /* the two values on top */
    text_t *t = &e->c;
    switch (op) {
    case OP_LINE:   out(t, "    g_line = %u;\n", u); break;
    case OP_PUSH8:  out(t, "    s%d = %d;\n", d, (int)(int8_t)at[1]); break;
    case OP_PUSH32: out(t, "    s%d = (int32_t)%uu;\n", d, (unsigned)rd32(at + 1)); break;
    case OP_ADDG:   out(t, "    s%d = %u;\n", d, u); break;
    case OP_ADDG32: out(t, "    s%d = %u;\n", d, (unsigned)rd32(at + 1)); break;
    case OP_ADDL:   out(t, "    s%d = (int32_t)(fp + %uu);\n", d, u); break;
    case OP_LD1:    out(t, "    s%d = ld1_(s%d);\n", b, b); break;
    case OP_LD4:    out(t, "    s%d = ld4_(s%d);\n", b, b); break;
    case OP_ST1:    out(t, "    s%d = st1_(s%d, s%d);\n", a, a, b); break;
    case OP_ST4:    out(t, "    s%d = st4_(s%d, s%d);\n", a, a, b); break;
    case OP_LDREF:  out(t, "    s%d = ld4_((int32_t)(fp + %uu));\n    s%d = ld4_((int32_t)(fp + %uu));\n", d, u, d + 1, u + 4); break;
    case OP_STREF:  out(t, "    st4_((int32_t)(fp + %uu), s%d);\n    st4_((int32_t)(fp + %uu), s%d);\n", u, a, u + 4, b); break;
    case OP_INDEX:  out(t, "    s%d = index_(s%d, s%d, s%d, %uu);\n", d - 3, d - 3, a, b, u); break;
    case OP_INDEXW: out(t, "    s%d = index_(s%d, s%d, s%d, %uu);\n", d - 3, d - 3, a, b, u); break;
    case OP_COPY:   out(t, "    memmove(at_(s%d, %uu), at_(s%d, %uu), %uu);\n", a, u, b, u, u); break;
    case OP_LEN:    out(t, "    s%d = s%d;\n", a, b); break;
    case OP_ALLOCA: out(t, "    s%d = s%d;\n    s%d = alloca_(s%d, %uu);\n", d, b, b, b, u); break;
    case OP_MARK:   out(t, "    st4_((int32_t)(fp + %uu), (int32_t)g_top);\n", u); break;
    case OP_RESET:  out(t, "    g_top = (uint32_t)ld4_((int32_t)(fp + %uu));\n", u); break;
    case OP_ZERO:   out(t, "    zero_(s%d, s%d);\n", a, b); break;
    case OP_STRINIT:
        out(t, "    copy_(%uu, lit%u + %uu, %uu);\n", (unsigned)rd32(at + 1), seg->screen, (unsigned)rd32(at + 5),
            (unsigned)rd16(at + 9));
        break;
    case OP_DUP:    out(t, "    s%d = s%d;\n", d, b); break;
    case OP_DROP:   break;
    case OP_NEG:    out(t, "    s%d = (int32_t)(0u - (uint32_t)s%d);\n", b, b); break;
    case OP_BNOT:   out(t, "    s%d = ~s%d;\n", b, b); break;
    case OP_NOT:    out(t, "    s%d = !s%d;\n", b, b); break;
    case OP_BOOL:   out(t, "    s%d = s%d != 0;\n", b, b); break;
    case OP_CHAR:   out(t, "    s%d &= 255;\n", b); break;
    case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV: case OP_MOD:
        out(t, "    s%d = %s_(s%d, s%d);\n", a, int_op[op - OP_ADD], a, b);
        break;
    case OP_AND:    out(t, "    s%d &= s%d;\n", a, b); break;
    case OP_OR:     out(t, "    s%d |= s%d;\n", a, b); break;
    case OP_XOR:    out(t, "    s%d ^= s%d;\n", a, b); break;
    case OP_SHL:    out(t, "    s%d = (int32_t)((uint32_t)s%d << (s%d & 31));\n", a, a, b); break;
    case OP_SHR:    out(t, "    s%d = s%d >> (s%d & 31);\n", a, a, b); break;
    case OP_EQ: case OP_NE: case OP_LT: case OP_LE: case OP_GT: case OP_GE:
        out(t, "    s%d = s%d %s s%d;\n", a, a, compare[op - OP_EQ], b);
        break;
    case OP_FNEG:   out(t, "    s%d = bits_(-real_(s%d));\n", b, b); break;
    case OP_I2F:    out(t, "    s%d = bits_((float)s%d);\n", b, b); break;
    case OP_I2F1:   out(t, "    s%d = bits_((float)s%d);\n", a, a); break;
    case OP_F2I:    out(t, "    s%d = f2i_(real_(s%d));\n", b, b); break;
    case OP_FADD: case OP_FSUB: case OP_FMUL: case OP_FDIV:
        out(t, "    s%d = bits_(real_(s%d) %s real_(s%d));\n", a, a, float_op[op - OP_FADD], b);
        break;
    case OP_FEQ: case OP_FNE: case OP_FLT: case OP_FLE: case OP_FGT: case OP_FGE:
        out(t, "    s%d = real_(s%d) %s real_(s%d);\n", a, a, compare[op - OP_FEQ], b);
        break;
    case OP_JMP: case OP_JZ: case OP_JNZ: {
        unsigned to = (unsigned)((int32_t)(pc + 3) + (int16_t)u);
        if (op == OP_JMP) out(t, "    goto L%u;\n", to);
        else out(t, "    if (%ss%d) goto L%u;\n", op == OP_JZ ? "!" : "", b, to);
        break;
    }
    case OP_CALL: {
        int argc = e->funcs[u * MUI_SC_FUNC + 14];
        if (returns(e, u)) out(t, "    s%d = f%u(", d - argc, u);
        else out(t, "    f%u(", u);
        for (int i = 0; i < argc; i++) out(t, "%ss%d", i ? ", " : "", d - argc + i);
        str(t, ");\n");
        break;
    }
    case OP_BOARD: {
        const uint8_t *entry = e->boards + u * MUI_SC_BOARD;
        const char *name = name_at(e, rd32(entry)), *sig = name_at(e, rd32(entry + 4));
        int first = d - (int)at[3], cell = first;
        str(t, "    ");
        if (sig[0] != 'v') out(t, "s%d = %s", first, sig[0] == 'f' ? "bits_(" : "");
        out(t, "board_%.200s(", name);
        for (const char *p = sig + 1; *p; p++) {
            if (p != sig + 1) str(t, ", ");
            if (*p == '{') {            /* a struct: its size is the last 4 hex digits */
                unsigned size = 0;
                sscanf(p + 9, "%4x", &size);
                p += 13;
                if (p[1] == '[') {
                    out(t, "array_(s%d, s%d, %uu), (size_t)s%d", cell, cell + 1, size, cell + 1);
                    cell += 2;
                    p++;
                } else {
                    out(t, "pointer_(s%d, %uu)", cell, size);
                    cell++;
                }
            } else if (p[1] == '[') {
                const char *type = *p == 'i' ? "int32_t" : *p == 'f' ? "float" : *p == 'b' ? "bool" : "char";
                out(t, "(%s *)array_(s%d, s%d, sizeof(%s)), (size_t)s%d", type, cell, cell + 1, type, cell + 1);
                cell += 2;
                p++;
            } else {
                if (*p == 'f') out(t, "real_(s%d)", cell);
                else if (*p == 'b') out(t, "s%d != 0", cell);
                else if (*p == 'c') out(t, "(char)s%d", cell);
                else out(t, "s%d", cell);
                cell++;
            }
        }
        str(t, sig[0] == 'f' ? "));\n" : ");\n");
        break;
    }
    case OP_RET:    str(t, "    goto done;\n"); break;
    case OP_RETV:   out(t, "    r = s%d;\n    goto done;\n", b); break;
    case OP_PRINTI: out(t, "    print_int_(s%d);\n", b); break;
    case OP_PRINTF: out(t, "    print_float_(real_(s%d));\n", b); break;
    case OP_PRINTS: out(t, "    print_string_(s%d, s%d);\n", a, b); break;
    case OP_PARSEINT: out(t, "    s%d = parse_(s%d, s%d);\n", a, a, b); break;
    case OP_STRLEN: out(t, "    s%d = strlen_(s%d, s%d);\n", a, a, b); break;
    case OP_STRCMP: out(t, "    s%d = strcmp_(s%d, s%d, s%d, s%d);\n", d - 4, d - 4, d - 3, a, b); break;
    case OP_STRCPY: out(t, "    strcpy_(s%d, s%d, s%d, s%d);\n", d - 4, d - 3, a, b); break;
    case OP_STRCAT: out(t, "    strcat_(s%d, s%d, s%d, s%d);\n", d - 4, d - 3, a, b); break;
    case OP_EGET:   out(t, "    s%d = eget_(s%d, %u);\n", b, b, u); break;
    case OP_ESET:   out(t, "    s%d = eset_(s%d, %u, s%d);\n", a, a, u, b); break;
    case OP_EGETS:  out(t, "    egets_(s%d, s%d, s%d);\n", d - 3, a, b); break;
    case OP_ESETS:  out(t, "    esets_(s%d, s%d, s%d);\n", d - 3, a, b); break;
    case OP_FMT:    out(t, "    format_(s%d, s%d, s%d, %u, %u);\n", d - 3, a, b, (unsigned)at[1], (unsigned)at[2]); break;
    case OP_ASSET: {
        unsigned size = rd16(at + 2);
        if (at[1] == AS_FIND) out(t, "    s%d = muis_asset_find((const char *)g_names + s%d);\n", b, b);
        else if (at[1] == AS_SIZE) out(t, "    s%d = muis_asset_size(s%d);\n", b, b);
        else if (at[1] == AS_GET) out(t, "    s%d = aget_(s%d, s%d, %u);\n", a, a, b, size);
        else if (at[1] == AS_READ) out(t, "    s%d = aread_(s%d, s%d, s%d, s%d, %u);\n", d - 4, d - 4, d - 3, a, b, size);
        else out(t, "    s%d = atext_(s%d, s%d, s%d, s%d);\n", d - 4, d - 4, d - 3, a, b);
        break;
    }
    case OP_SYS: {
        int n = sys_cells(u), first = d - n;
        str(t, "    {\n        int32_t c_[] = { 0");
        for (int i = 0; i < n; i++) out(t, ", s%d", first + i);
        str(t, " };\n        ");
        if (sys_args[u][0] != 'v') out(t, "s%d = ", first);
        out(t, "sys_(%uu, c_ + 1);\n    }\n", u);
        break;
    }
    case OP_NEW:
        out(t, "    s%d = made_(muis_add_%s(id_(s%d)));\n", b, name_at(e, u), b);
        break;
    case OP_PART:
        out(t, "    s%d = part_(s%d, %uu);\n", b, b, u);
        break;
    case OP_HERE:
        out(t, "    s%d = part_(made_(muis_event_copy()), %uu);\n", d, u);
        break;
    default:        t->failed = true; break;
    }
}

static void prototype(emit_t *e, unsigned i)
{
    const uint8_t *f = e->funcs + i * MUI_SC_FUNC;
    out(&e->c, "static MUIS_CODE(%u) %s f%u(", (unsigned)f[15], returns(e, i) ? "int32_t" : "void", i);
    for (int n = 0; n < f[14]; n++) out(&e->c, "%sint32_t a%d", n ? ", " : "", n);
    str(&e->c, f[14] ? ")" : "void)");
}

/* Follows the code of a function from its start, to find the instructions that
 * run and the depth of the stack at each, and then writes them in order. */
static void function(emit_t *e, unsigned index)
{
    const uint8_t *f = e->funcs + index * MUI_SC_FUNC;
    segment_t seg = segment(e, f[15]);
    uint32_t start = rd32(f + 8), frame = rd16(f + 12);
    int *depth = (int *)malloc((seg.size ? seg.size : 1) * sizeof *depth);
    uint32_t *todo = (uint32_t *)malloc((seg.size ? seg.size : 1) * sizeof *todo);
    uint8_t *target = (uint8_t *)calloc(seg.size ? seg.size : 1, 1);
    if (!depth || !todo || !target || start >= seg.size) {
        e->c.failed = true;
        goto end;
    }
    for (uint32_t i = 0; i < seg.size; i++) depth[i] = -1;
    int most = 0;
    size_t ntodo = 0;
    depth[start] = 0;
    todo[ntodo++] = start;
    while (ntodo) {
        uint32_t pc = todo[--ntodo];
        uint8_t op = seg.code[pc];
        uint32_t next = pc + 1 + operand_size(op);
        int d = depth[pc], after = d + effect(e, seg.code + pc);
        if (after > most) most = after;
        if (op == OP_ALLOCA && d + 1 > most) most = d + 1;
        if (op == OP_LDREF && d + 2 > most) most = d + 2;
        uint32_t to[2];
        int n = 0;
        if (op != OP_JMP && op != OP_RET && op != OP_RETV) to[n++] = next;
        if (op == OP_JMP || op == OP_JZ || op == OP_JNZ) {
            uint32_t jump = (uint32_t)((int32_t)next + (int16_t)rd16(seg.code + pc + 1));
            to[n++] = jump;
            if (jump < seg.size) target[jump] = 1;
        }
        for (int i = 0; i < n; i++)
            if (to[i] < seg.size && depth[to[i]] < 0) {
                depth[to[i]] = after;
                todo[ntodo++] = to[i];
            }
    }

    prototype(e, index);
    str(&e->c, "\n{\n");
    for (int i = 0; i < most; i++) out(&e->c, "    int32_t s%d = 0;\n", i);
    out(&e->c, "    uint32_t fp = enter_(%uu);\n", (unsigned)frame);
    if (returns(e, index)) str(&e->c, "    int32_t r = 0;\n");
    for (int i = 0; i < f[14]; i++) out(&e->c, "    memcpy(g_memory.b + fp + %d, &a%d, 4);\n", 4 * i, i);
    str(&e->c, "    (void)fp;\n");
    for (int i = 0; i < most; i++) out(&e->c, "    (void)s%d;\n", i);
    for (uint32_t pc = start; pc < seg.size; pc++) {
        if (depth[pc] < 0) continue;
        if (target[pc]) out(&e->c, "L%u:;\n", (unsigned)pc);
        instruction(e, &seg, pc, depth[pc]);
    }
    out(&e->c, "done:\n    leave_(fp);\n%s}\n\n", returns(e, index) ? "    return r;\n" : "");
end:
    free(depth);
    free(todo);
    free(target);
}

/* ---------------------------------------------------------------- the program */

/* What every export needs: checked memory, arithmetic, strings, and elements */
static const char *const prelude[] = {
    "#include <setjmp.h>\n#include <stdio.h>\n#include <string.h>\n\n#include \"muis_scripts.h\"\n\n"
    "#if defined(__GNUC__)\n#define MUIS_UNUSED __attribute__((unused))\n#else\n#define MUIS_UNUSED\n#endif\n\n",
    "static uint32_t g_top, g_depth;\nstatic uint8_t g_screen, g_running;\nstatic unsigned g_line;\nstatic jmp_buf g_trap;\n\n"
    "static MUIS_UNUSED void trap_(muis_trap_t why) { muis_fault = why; muis_fault_line = g_line; longjmp(g_trap, 1); }\n\n",
    "static MUIS_UNUSED uint8_t *at_(int32_t addr, uint32_t size)\n{\n"
    "#if MUIS_CHECKS\n"
    "    if ((uint32_t)addr > sizeof g_memory.b || size > sizeof g_memory.b - (uint32_t)addr) trap_(MUIS_E_INDEX);\n"
    "#else\n    (void)size;\n#endif\n    return g_memory.b + (uint32_t)addr;\n}\n"
    "static MUIS_UNUSED int32_t ld1_(int32_t a) { return *at_(a, 1); }\n"
    "static MUIS_UNUSED int32_t ld4_(int32_t a) { int32_t v; memcpy(&v, at_(a, 4), 4); return v; }\n"
    "static MUIS_UNUSED int32_t st1_(int32_t a, int32_t v) { uint8_t *p = at_(a, 1); *p = (uint8_t)v; return *p; }\n"
    "static MUIS_UNUSED int32_t st4_(int32_t a, int32_t v) { memcpy(at_(a, 4), &v, 4); return v; }\n",
    "static MUIS_UNUSED int32_t index_(int32_t addr, int32_t len, int32_t i, uint32_t size)\n{\n"
    "#if MUIS_CHECKS\n    if ((uint32_t)i >= (uint32_t)len) trap_(MUIS_E_INDEX);\n#else\n    (void)len;\n#endif\n"
    "    return (int32_t)((uint32_t)addr + (uint32_t)i * size);\n}\n"
    "static MUIS_UNUSED uint32_t enter_(uint32_t size)\n{\n"
    "    uint32_t fp = g_top;\n"
    "    if (g_depth >= MUIS_DEPTH || size > sizeof g_memory.b - g_top) trap_(MUIS_E_STACK);\n"
    "    g_depth++;\n    g_top += size;\n    memset(g_memory.b + fp, 0, size);\n    return fp;\n}\n"
    "static MUIS_UNUSED void leave_(uint32_t fp) { g_depth--; g_top = fp; }\n",
    "static MUIS_UNUSED int32_t alloca_(int32_t n, uint32_t size)\n{\n"
    "    uint32_t addr = g_top, bytes;\n"
    "    if ((uint32_t)n > (sizeof g_memory.b - g_top) / size) trap_(MUIS_E_STACK);\n"
    "    bytes = ((uint32_t)n * size + 3u) & ~3u;\n"
    "    if (bytes > sizeof g_memory.b - g_top) trap_(MUIS_E_STACK);\n"
    "    memset(g_memory.b + addr, 0, bytes);\n    g_top += bytes;\n    return (int32_t)addr;\n}\n"
    "static MUIS_UNUSED void zero_(int32_t a, int32_t n) { memset(at_(a, (uint32_t)n), 0, (uint32_t)n); }\n"
    "static MUIS_UNUSED void copy_(uint32_t a, const uint8_t *from, uint32_t n) { memcpy(at_((int32_t)a, n), from, n); }\n"
    "static MUIS_UNUSED void *pointer_(int32_t a, uint32_t size) { return a == INT32_MIN ? NULL : (void *)at_(a, size); }\n"
    "static MUIS_UNUSED void *array_(int32_t a, int32_t n, size_t size)\n{\n"
    "    if ((uint32_t)n > sizeof g_memory.b / size) trap_(MUIS_E_INDEX);\n"
    "    return at_(a, (uint32_t)(n * size));\n}\n",
    "static MUIS_UNUSED int32_t add_(int32_t a, int32_t b) { return (int32_t)((uint32_t)a + (uint32_t)b); }\n"
    "static MUIS_UNUSED int32_t sub_(int32_t a, int32_t b) { return (int32_t)((uint32_t)a - (uint32_t)b); }\n"
    "static MUIS_UNUSED int32_t mul_(int32_t a, int32_t b) { return (int32_t)((uint32_t)a * (uint32_t)b); }\n"
    "static MUIS_UNUSED int32_t div_(int32_t a, int32_t b)\n{\n"
    "    if (!b) trap_(MUIS_E_DIVIDE);\n    return b == -1 ? (int32_t)(0u - (uint32_t)a) : a / b;\n}\n"
    "static MUIS_UNUSED int32_t mod_(int32_t a, int32_t b)\n{\n"
    "    if (!b) trap_(MUIS_E_DIVIDE);\n    return b == -1 ? 0 : a % b;\n}\n"
    "#if MUIS_FLOAT\n"
    "static MUIS_UNUSED float real_(int32_t v) { float f; memcpy(&f, &v, 4); return f; }\n"
    "static MUIS_UNUSED int32_t bits_(float f) { int32_t v; memcpy(&v, &f, 4); return v; }\n"
    "static MUIS_UNUSED int32_t f2i_(float x)\n{\n"
    "    return x >= 2147483648.0f ? INT32_MAX : x <= -2147483648.0f ? INT32_MIN : x == x ? (int32_t)x : 0;\n}\n"
    "#endif\n",
    "static MUIS_UNUSED uint32_t length_(const uint8_t *p, uint32_t cap)\n{\n"
    "    uint32_t n = 0;\n    while (n < cap && p[n]) n++;\n    return n;\n}\n"
    "static MUIS_UNUSED int32_t strlen_(int32_t a, int32_t cap) { return (int32_t)length_(at_(a, (uint32_t)cap), (uint32_t)cap); }\n"
    "static MUIS_UNUSED int32_t parse_(int32_t a, int32_t cap)\n{\n"
    "    const uint8_t *s = at_(a, (uint32_t)cap);\n"
    "    uint32_t i = 0, v = 0, n = (uint32_t)cap, most, digit;\n    int minus;\n"
    "    while (i < n && (s[i] == ' ' || s[i] == '\\t')) i++;\n"
    "    minus = i < n && s[i] == '-';\n    if (i < n && (s[i] == '-' || s[i] == '+')) i++;\n"
    "    most = minus ? 0x80000000u : 0x7fffffffu;\n"
    "    for (; i < n && s[i] >= '0' && s[i] <= '9'; i++) {\n"
    "        digit = (uint32_t)(s[i] - '0');\n"
    "        v = v > (most - digit) / 10u ? most : v * 10u + digit;\n    }\n"
    "    return (int32_t)(minus ? 0u - v : v);\n}\n"
    "static MUIS_UNUSED int32_t strcmp_(int32_t a, int32_t ac, int32_t b, int32_t bc)\n{\n"
    "    const uint8_t *d = at_(a, (uint32_t)ac), *p = at_(b, (uint32_t)bc);\n"
    "    uint32_t m = length_(d, (uint32_t)ac), n = length_(p, (uint32_t)bc);\n"
    "    int c = memcmp(d, p, m < n ? m : n);\n"
    "    return c ? (c > 0 ? 1 : -1) : (m > n) - (m < n);\n}\n",
    "static MUIS_UNUSED void join_(int32_t a, int32_t ac, int32_t b, int32_t bc, int append)\n{\n"
    "    uint8_t *d = at_(a, (uint32_t)ac);\n    const uint8_t *p = at_(b, (uint32_t)bc);\n"
    "    uint32_t cap = (uint32_t)ac, n = length_(p, (uint32_t)bc), start;\n"
    "    if (!cap) return;\n    start = append ? length_(d, cap) : 0;\n    if (start >= cap) start = cap - 1;\n"
    "    if (n > cap - 1 - start) n = cap - 1 - start;\n    memmove(d + start, p, n);\n    d[start + n] = 0;\n}\n"
    "static MUIS_UNUSED void strcpy_(int32_t a, int32_t ac, int32_t b, int32_t bc) { join_(a, ac, b, bc, 0); }\n"
    "static MUIS_UNUSED void strcat_(int32_t a, int32_t ac, int32_t b, int32_t bc) { join_(a, ac, b, bc, 1); }\n\n",
};

/* Only for a script that prints */
static const char print_code[] =
    "static MUIS_UNUSED void print_int_(int32_t v) { char t[16]; snprintf(t, sizeof t, \"%ld\", (long)v); muis_print(t); }\n"
    "static MUIS_UNUSED char *digits_(char *out, uint32_t v)\n{\n"
    "    char d[10];\n    int n = 0;\n    do d[n++] = (char)('0' + v % 10u); while ((v /= 10u) != 0);\n"
    "    while (n) *out++ = d[--n];\n    *out = 0;\n    return out;\n}\n"
    "#if MUIS_FLOAT\n"
    "static MUIS_UNUSED void print_float_(float x)\n{\n"
    "    char t[24], *out = t;\n    uint32_t whole, part, unit;\n"
    "    if (x != x) { muis_print(\"nan\"); return; }\n    if (x < 0) { *out++ = '-'; x = -x; }\n"
    "    if (!(x < 4294967040.0f)) strcpy(out, \"big\");\n    else {\n"
    "        whole = (uint32_t)x;\n        part = (uint32_t)((x - (float)whole) * 1000.0f + 0.5f);\n"
    "        if (part >= 1000u) { part -= 1000u; whole++; }\n        out = digits_(out, whole);\n"
    "        if (part) {\n            *out++ = '.';\n"
    "            for (unit = 100; part; unit /= 10u) { *out++ = (char)('0' + part / unit); part %= unit; }\n"
    "            *out = 0;\n        }\n    }\n    muis_print(t);\n}\n"
    "#endif\n"
    "static MUIS_UNUSED void print_string_(int32_t a, int32_t cap)\n{\n"
    "    const uint8_t *p = at_(a, (uint32_t)cap);\n    uint32_t n = length_(p, (uint32_t)cap);\n    char t[96];\n"
    "    if (n >= sizeof t) n = sizeof t - 1;\n    memcpy(t, p, n);\n    t[n] = 0;\n    muis_print(t);\n}\n\n";

/* Only for a script that formats numbers: as `OP_FMT` in the VM */
static const char format_code[] =
    "static MUIS_UNUSED char *number_(char *out, uint32_t v)\n{\n"
    "    char d[10];\n    int n = 0;\n    do d[n++] = (char)('0' + v % 10u); while ((v /= 10u) != 0);\n"
    "    while (n) *out++ = d[--n];\n    *out = 0;\n    return out;\n}\n"
    "#if MUIS_FLOAT\n"
    "static MUIS_UNUSED void float_(char *out, float x, int n)     /* -1: up to 3 decimals */\n{\n"
    "    uint32_t scale = 1, whole, part;\n    int i, decimals = n < 0 ? 3 : n > 6 ? 6 : n;\n"
    "    if (x != x) { strcpy(out, \"nan\"); return; }\n    if (x < 0) { *out++ = '-'; x = -x; }\n"
    "    if (!(x < 4294967040.0f)) { strcpy(out, \"big\"); return; }\n"
    "    for (i = 0; i < decimals; i++) scale *= 10u;\n"
    "    whole = (uint32_t)x;\n    part = (uint32_t)((x - (float)whole) * (float)scale + 0.5f);\n"
    "    if (part >= scale) { part -= scale; whole++; }\n    out = number_(out, whole);\n"
    "    if (!decimals || (n < 0 && !part)) return;\n    *out++ = '.';\n"
    "    for (scale /= 10u; scale && (n >= 0 || part % (scale * 10u)); scale /= 10u)\n"
    "        *out++ = (char)('0' + part / scale % 10u);\n    *out = 0;\n}\n"
    "#endif\n"
    "static MUIS_UNUSED void format_(int32_t a, int32_t cap_, int32_t v, int kind, int n)\n{\n"
    "    uint8_t *d = at_(a, (uint32_t)cap_);\n    uint32_t cap = (uint32_t)cap_, start, len;\n"
    "    char t[24], digits[12], *p = t;\n"
    "#if MUIS_FLOAT\n"
    "    if (kind >= 2) float_(t, real_(v), kind == 2 ? -1 : n);\n"
    "    else\n"
    "#endif\n"
    "    if (kind == 1) { t[0] = (char)v; t[1] = 0; }\n"
    "    else {\n        int i, sign = v < 0;\n"
    "        len = (uint32_t)(number_(digits, sign ? 0u - (uint32_t)v : (uint32_t)v) - digits);\n"
    "        if (n > 20) n = 20;\n        if (sign) *p++ = '-';\n"
    "        for (i = (int)len + sign; i < n; i++) *p++ = '0';\n        memcpy(p, digits, len + 1);\n    }\n"
    "    if (!cap) return;\n    start = length_(d, cap);\n    len = (uint32_t)strlen(t);\n"
    "    if (start >= cap) start = cap - 1;\n    if (len > cap - 1 - start) len = cap - 1 - start;\n"
    "    memcpy(d + start, t, len);\n    d[start + len] = 0;\n}\n\n";

/* Only for a script that asks its host for something: it does what `OP_SYS` does in the VM */
static const char sys_code[] =
    "static MUIS_UNUSED int32_t sys_(unsigned what, const int32_t *v)\n{\n"
    "    static const char *const args[] = MUIS_SYS_ARGS;\n"
    "    const char *k, *texts[2] = { \"\", \"\" };\n"
    "    int32_t numbers[3] = { 0, 0, 0 }, result = 0;\n    const int32_t *const start = v;\n"
    "    uint8_t *keep = NULL;\n    int nt = 0, nn = 0, null = 0;\n"
    "    for (k = args[what] + 1; *k; k++, v++) {\n"
    "        if (*k == 'i') numbers[nn++] = *v;\n"
    "        else if (*k == 'f') texts[nt++] = (const char *)g_names + *v;\n"
    "        else if (*k == 'e') { if (*v == INT32_MIN) null = 1; texts[nt++] = *v == INT32_MIN ? \"\" : id_(*v); }\n"
    "        else if (*k == 'a') keep = at_(*v, 32);\n"
    "        else {\n"
    "            const uint8_t *p = at_(v[0], (uint32_t)v[1]);\n"
    "            if (!memchr(p, 0, (uint32_t)v[1])) trap_(MUIS_E_INDEX);\n"
    "            texts[nt++] = (const char *)p;\n            v++;\n        }\n    }\n"
    "    if (what == MUIS_SYS_SOURCE) { keep[0] = 0; texts[0] = (const char *)keep; }\n"
    "    if (!(what == MUIS_SYS_IS && null)) {\n"
    "        if (keep && strlen(texts[0]) >= 32) result = 0;\n"
    "        else if (!muis_system(what, numbers, texts, &result)) trap_(MUIS_E_ELEMENT);\n    }\n"
    "    if (what == MUIS_SYS_FIND) {\n"
    "        if (!result) return INT32_MIN;\n        memmove(keep, texts[0], strlen(texts[0]) + 1);\n"
    "        return 0x40000000 + (int32_t)(keep - g_memory.b);\n    }\n"
    "    if (what == MUIS_SYS_SOURCE) {\n        keep[31] = 0;\n"
    "        return result && keep[0] ? 0x40000000 + (int32_t)(keep - g_memory.b) : INT32_MIN;\n    }\n"
    "    if (what == MUIS_SYS_IS) return result ? *start : INT32_MIN;\n"
    "    return result;\n}\n\n";

/* Only for a script that reads assets: it does what `OP_ASSET` does in the VM */
static const char asset_code[] =
    "static uint32_t aleft_(int32_t h, int32_t off)\n{\n"
    "    const int32_t total = muis_asset_size(h);\n"
    "    return total >= 0 && off >= 0 && off <= total ? (uint32_t)(total - off) : 0;\n}\n"
    "static MUIS_UNUSED int32_t aget_(int32_t h, int32_t off, unsigned size)\n{\n"
    "    uint8_t b[4] = { 0, 0, 0, 0 };\n    const unsigned width = size & 7u;\n    uint32_t v;\n"
    "    if (aleft_(h, off) < width || !muis_asset_read(h, (uint32_t)off, b, width)) return 0;\n"
    "    v = (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);\n"
    "    if (size & 8u) return width == 1 ? (int32_t)(int8_t)b[0] : (int32_t)(int16_t)v;\n"
    "    return (int32_t)v;\n}\n"
    "static MUIS_UNUSED int32_t aread_(int32_t h, int32_t off, int32_t to, int32_t count, uint32_t size)\n{\n"
    "    const uint32_t left = aleft_(h, off), n = (uint32_t)count;\n    uint32_t got;\n    uint8_t *d;\n"
    "    if (n > sizeof g_memory.b / size) trap_(MUIS_E_INDEX);\n    d = at_(to, n * size);\n"
    "    got = left / size < n ? left / size : n;\n"
    "    if (got && !muis_asset_read(h, (uint32_t)off, d, got * size)) got = 0;\n    return (int32_t)got;\n}\n"
    "static MUIS_UNUSED int32_t atext_(int32_t h, int32_t off, int32_t to, int32_t cap)\n{\n"
    "    const uint32_t left = aleft_(h, off), n = (uint32_t)cap;\n    uint32_t got;\n    uint8_t *d = at_(to, n);\n"
    "    if (!n) return 0;\n    got = left < n - 1 ? left : n - 1;\n"
    "    if (got && !muis_asset_read(h, (uint32_t)off, d, got)) got = 0;\n    d[got] = 0;\n    return (int32_t)got;\n}\n\n";

/* Only for a script that uses elements */
static const char element_code[] =
    "static const char *const g_property[] = { \"x\", \"y\", \"w\", \"h\", \"hidden\", \"enabled\", \"opacity\", \"checked\",\n"
    "                                          \"value\", \"selected\", \"choice\", \"text\" };\n"
    "static MUIS_UNUSED int32_t made_(int n)\n{\n"
    "    return n > 0 && n < 0x1000 ? 0x1000FFFF + (n << 16) : INT32_MIN;\n}\n"
    "static MUIS_UNUSED int32_t part_(int32_t e, unsigned name)\n{\n"
    "    if (e < 0 || (e & 0x70000000) != 0x10000000) trap_(MUIS_E_ELEMENT);\n"
    "    return (e & ~0xFFFF) | (int32_t)name;\n}\n"
    "static MUIS_UNUSED const char *copy_id_(int32_t e)\n{\n"
    "    static char ids[2][32];\n    static int next;\n    char *out = ids[next ^= 1], digits[5];\n"
    "    unsigned number = ((uint32_t)e >> 16) & 0xFFFu, name = (uint32_t)e & 0xFFFFu;\n    int n = 0, d = 0;\n"
    "    do digits[d++] = (char)('0' + number % 10); while ((number /= 10) != 0);\n"
    "    out[n++] = '#';\n    while (d) out[n++] = digits[--d];\n"
    "    if (name != 0xFFFFu) {\n        const char *part = (const char *)g_names + name;\n        out[n++] = '.';\n"
    "        while (*part && n < 31) out[n++] = *part++;\n    }\n"
    "    out[n] = 0;\n    return out;\n}\n"
    "static MUIS_UNUSED const char *id_(int32_t off)\n{\n"
    "    if (off == 0x20000000) return g_self;\n"
    "    if (off == 0x30000000) return \"\";\n"
    "    if (off >= 0x40000000) return (const char *)at_(off - 0x40000000, 32);\n"
    "    if (off >= 0x10000000 && off < 0x20000000) return copy_id_(off);\n"
    "    if ((uint32_t)off >= sizeof g_names) trap_(MUIS_E_ELEMENT);\n    return (const char *)g_names + off;\n}\n"
    "static MUIS_UNUSED int32_t eget_(int32_t e, int p)\n{\n"
    "    int32_t n = 0;\n    const char *text = NULL;\n"
    "    if (!muis_element_get(id_(e), g_property[p], &n, &text)) trap_(MUIS_E_ELEMENT);\n    return n;\n}\n"
    "static MUIS_UNUSED int32_t eset_(int32_t e, int p, int32_t n)\n{\n"
    "    if (!muis_element_set(id_(e), g_property[p], n, NULL)) trap_(MUIS_E_ELEMENT);\n    return n;\n}\n"
    "static MUIS_UNUSED void egets_(int32_t e, int32_t a, int32_t cap)\n{\n"
    "    uint8_t *d = at_(a, (uint32_t)cap);\n    int32_t n = 0;\n    const char *text = NULL;\n    uint32_t len = 0;\n"
    "    if (!muis_element_get(id_(e), \"text\", &n, &text) || !text) trap_(MUIS_E_ELEMENT);\n"
    "    while (len + 1 < (uint32_t)cap && text[len]) len++;\n"
    "    if (cap) { memmove(d, text, len); d[len] = 0; }\n}\n"
    "static MUIS_UNUSED void esets_(int32_t e, int32_t a, int32_t cap)\n{\n"
    "    const uint8_t *p = at_(a, (uint32_t)cap);\n    uint32_t len = length_(p, (uint32_t)cap);\n    char copy[64];\n"
    "    if (len >= sizeof copy) len = sizeof copy - 1;\n    memcpy(copy, p, len);\n    copy[len] = 0;\n"
    "    if (!muis_element_set(id_(e), \"text\", 0, copy)) trap_(MUIS_E_ELEMENT);\n}\n\n";

static const char header_top[] =
    "/* SPDX-License-Identifier: Apache-2.0 */\n"
    "/* Made from the scripts. Don't edit it. */\n#ifndef MUIS_SCRIPTS_H\n#define MUIS_SCRIPTS_H\n\n"
    "#include <stdbool.h>\n#include <stddef.h>\n#include <stdint.h>\n\n"
    "#ifndef MUIS_CHECKS\n#define MUIS_CHECKS 1    /* 0 removes the checks of indexes. */\n#endif\n"
    "#ifndef MUIS_STACK\n#define MUIS_STACK 1024  /* Bytes for the local variables of running functions. */\n#endif\n"
    "#ifndef MUIS_DEPTH\n#define MUIS_DEPTH 16    /* The deepest chain of calls. */\n#endif\n\n"
    "/* To place the code and the texts of a screen, define these before this file\n"
    " * is compiled, as section attributes. Screen 0 is the root script. */\n"
    "#ifndef MUIS_CODE\n#define MUIS_CODE(screen)\n#endif\n"
    "#ifndef MUIS_DATA\n#define MUIS_DATA(screen)\n#endif\n\n"
    "#ifdef __cplusplus\nextern \"C\" {\n#endif\n\n"
    "typedef enum { MUIS_OK, MUIS_E_INDEX, MUIS_E_STACK, MUIS_E_DIVIDE, MUIS_E_ELEMENT } muis_trap_t;\n"
    "extern muis_trap_t muis_fault;       /* Why the last call stopped, */\n"
    "extern unsigned muis_fault_line;    /* and on which line. */\n\n"
    "/* Call these from the main context. `muis_init()` sets the variables and loads\n"
    " * the `persist` ones. Call `muis_enter()` each time a screen loads. `muis_call()`\n"
    " * runs a handler or an event by name. The first letter of `signature` is the\n"
    " * result, and each letter after it is an argument: `v` (no result), `i`, `f`,\n"
    " * `c`, `b`, or `e`. So \"v\" takes nothing, and \"vi\" takes one `int`. An `e`\n"
    " * argument is `muis_element(id)`. It returns false if no function has this name\n"
    " * and signature, or if it stops early. */\n"
    "bool muis_init(void);\nbool muis_enter(unsigned screen);\n"
    "/* Runs the `bind` statements of the screen. Call it after `muis_enter()` and\n"
    " * `muis_call()`, and when the user changes an element. */\n"
    "bool muis_bind(void);\n"
    "bool muis_call(const char *name, const char *signature, const int32_t *args);\n"
    "int32_t muis_element(const char *id);\n\n"
    "/* For a function that takes arrays or struct pointers. `args` holds one value\n"
    " * for each other parameter, and `data` one entry for each of those. */\n"
    "typedef struct { const void *data; size_t count; } muis_data_t;\n"
    "bool muis_event(const char *name, const char *signature, const int32_t *args, const muis_data_t *data);\n\n";

/* The `board_` prototypes, which are those of `board_api.h`, so that one
 * implementation serves both */
static bool board_prototypes(const mui_sc_source_t *board, text_t *t)
{
    mui_sc_board_api_t api;
    bool ok = mui_sc_board_api(board, &api);
    if (ok) {
        static const char from[] = "/* You write these. */\n";
        const char *a = strstr(api.header, from), *b = a ? strstr(a, "\n/* Call these") : NULL;
        ok = b != NULL;
        if (ok) add(t, a, (size_t)(b - a));
    }
    mui_sc_board_api_free(&api);
    return ok;
}

static void program(emit_t *e)
{
    text_t *t = &e->c;
    bool prints = false, elements = false, asks = false, formats = false, loads = e->npersists != 0;
    bool assets = false;
    for (unsigned i = 0; i <= e->nscreens; i++) {
        segment_t seg = segment(e, i ? e->screens[(i - 1) * MUI_SC_SCREEN] : 0);
        for (uint32_t pc = 0; pc < seg.size; pc += 1 + operand_size(seg.code[pc])) {
            uint8_t op = seg.code[pc];
            if (op == OP_PRINTI || op == OP_PRINTF || op == OP_PRINTS) prints = true;
            if (op == OP_EGET || op == OP_ESET || op == OP_EGETS || op == OP_ESETS) elements = true;
            if (op == OP_NEW || op == OP_PART || op == OP_HERE) elements = true;
            if (op == OP_SYS) asks = elements = true;
            if (op == OP_FMT) formats = true;
            if (op == OP_ASSET) assets = true;
        }
    }
    str(t, "/* SPDX-License-Identifier: Apache-2.0 */\n/* Made from the scripts. Don't edit it. */\n");
    out(t, "#define MUIS_GLOBALS %uu\n", (unsigned)((e->globals + 3u) & ~3u));
    /* a script without `float` gets no code that could link the soft-float routines */
    out(t, "#define MUIS_FLOAT %d\n", (e->image[5] & MUI_SC_NEEDS_FLOAT) != 0);
    str(t, prelude[0]);
    str(t, "static union { uint8_t b[MUIS_GLOBALS + MUIS_STACK]; uint32_t align; } g_memory;\n"
           "muis_trap_t muis_fault;\nunsigned muis_fault_line;\n");
    for (size_t i = 1; i < sizeof prelude / sizeof prelude[0]; i++) str(t, prelude[i]);
    bytes(t, "g_names", "", e->names, e->names_size);
    bytes(t, "lit0", "MUIS_DATA(0) ", e->code + e->code_size, e->lit_size);
    for (uint32_t i = 0; i < e->nscreens; i++) {
        const uint8_t *p = e->screens + i * MUI_SC_SCREEN;
        char name[16], place[20];
        snprintf(name, sizeof name, "lit%u", (unsigned)p[0]);
        snprintf(place, sizeof place, "MUIS_DATA(%u) ", (unsigned)p[0]);
        bytes(t, name, place, e->image + rd32(p + 4) + rd32(p + 8), rd32(p + 12));
    }
    if (prints) str(t, print_code);
    str(t, "static MUIS_UNUSED char g_self[32];\n");
    if (elements) str(t, element_code);
    if (asks) str(t, sys_code);
    if (formats) str(t, format_code);
    if (assets) str(t, asset_code);
    e->assets = assets;
    for (uint32_t i = 0; i < e->nfuncs; i++) { prototype(e, i); str(t, ";\n"); }
    str(t, "\n");
    for (uint32_t i = 0; i < e->nfuncs; i++) function(e, i);

    for (uint32_t i = 0; i < e->npersists; i++)
        out(t, "static uint8_t g_saved%u[%u];\n", (unsigned)i, (unsigned)rd32(e->persists + i * MUI_SC_PERSIST + 8));
    str(t, "\nstatic void save_(void)\n{\n");
    for (uint32_t i = 0; i < e->npersists; i++) {
        const uint8_t *p = e->persists + i * MUI_SC_PERSIST;
        unsigned addr = (unsigned)rd32(p + 4), size = (unsigned)rd32(p + 8);
        out(t, "    if (memcmp(g_saved%u, g_memory.b + %u, %u)) {\n        memcpy(g_saved%u, g_memory.b + %u, %u);\n"
               "        muis_save(%uu, g_saved%u, %uu);\n    }\n",
            (unsigned)i, addr, size, (unsigned)i, addr, size, (unsigned)rd32(p), (unsigned)i, size);
    }
    str(t, "}\n\n");

    str(t, "bool muis_init(void)\n{\n    memset(g_memory.b, 0, sizeof g_memory.b);\n    g_screen = 0;\n    g_depth = 0;\n"
           "    g_top = MUIS_GLOBALS;\n    muis_fault = MUIS_OK;\n    g_running = 1;\n"
           "    if (setjmp(g_trap)) { g_running = 0; return false; }\n    f0();\n");
    for (uint32_t i = 0; loads && i < e->npersists; i++) {
        const uint8_t *p = e->persists + i * MUI_SC_PERSIST;
        unsigned addr = (unsigned)rd32(p + 4), size = (unsigned)rd32(p + 8);
        out(t, "    muis_load(%uu, g_memory.b + %u, %uu);\n    memcpy(g_saved%u, g_memory.b + %u, %u);\n",
            (unsigned)rd32(p), addr, size, (unsigned)i, addr, size);
    }
    str(t, "    g_running = 0;\n    return true;\n}\n\n");

    str(t, "bool muis_enter(unsigned screen)\n{\n    if (g_running || screen > 255) return false;\n"
           "    muis_fault = MUIS_OK;\n    g_running = 1;\n");
    /* as the VM does it: a failure in `on_close` doesn't keep the screen */
    for (uint32_t i = 1; i < e->nfuncs; i++) {
        const uint8_t *f = e->funcs + i * MUI_SC_FUNC;
        if (!strcmp(name_at(e, rd32(f)), "on_close") && f[15])
            out(t, "    if (g_screen == %u) { if (!setjmp(g_trap)) f%u(); else { g_depth = 0; g_top = MUIS_GLOBALS; } }\n",
                (unsigned)f[15], (unsigned)i);
    }
    str(t, "    g_screen = (uint8_t)screen;\n"
           "    if (setjmp(g_trap)) { g_running = 0; g_depth = 0; g_top = MUIS_GLOBALS; save_(); return false; }\n");
    for (uint32_t i = 1; i < e->nfuncs; i++) {
        const uint8_t *f = e->funcs + i * MUI_SC_FUNC;
        if (!strcmp(name_at(e, rd32(f)), "@enter")) out(t, "    if (screen == %u) f%u();\n", (unsigned)f[15], (unsigned)i);
    }
    for (uint32_t i = 1; i < e->nfuncs; i++) {
        const uint8_t *f = e->funcs + i * MUI_SC_FUNC;
        if (!strcmp(name_at(e, rd32(f)), "on_open") && f[15])
            out(t, "    if (screen == %u) f%u();\n", (unsigned)f[15], (unsigned)i);
    }
    str(t, "    save_();\n    g_running = 0;\n    return true;\n}\n\n");

    str(t, "bool muis_bind(void)\n{\n    if (g_running) return false;\n    muis_fault = MUIS_OK;\n    g_running = 1;\n"
           "    if (setjmp(g_trap)) { g_running = 0; g_depth = 0; g_top = MUIS_GLOBALS; save_(); return false; }\n");
    for (uint32_t i = 1; i < e->nfuncs; i++) {
        const uint8_t *f = e->funcs + i * MUI_SC_FUNC;
        if (!strcmp(name_at(e, rd32(f)), "@bind")) out(t, "    if (g_screen == %u) f%u();\n", (unsigned)f[15], (unsigned)i);
    }
    str(t, "    save_();\n    g_running = 0;\n    return true;\n}\n\n");

    str(t, "static int32_t place_(const void *data, size_t count, uint32_t size)\n{\n"
           "    uint32_t addr = g_top, bytes;\n"
           "    if (count > (sizeof g_memory.b - g_top) / size) trap_(MUIS_E_STACK);\n"
           "    bytes = ((uint32_t)count * size + 3u) & ~3u;\n"
           "    if (bytes > sizeof g_memory.b - g_top) trap_(MUIS_E_STACK);\n"
           "    if (count) memcpy(g_memory.b + addr, data, count * size);\n    g_top += bytes;\n"
           "    return (int32_t)addr;\n}\n\n"
           "bool muis_event(const char *name, const char *signature, const int32_t *args, const muis_data_t *data)\n{\n"
           "    volatile bool found = false;\n    if (g_running) return false;\n    muis_fault = MUIS_OK;\n    g_running = 1;\n"
           "    (void)name;\n    (void)signature;\n    (void)args;\n    (void)data;\n    (void)place_;\n"
           "    if (setjmp(g_trap)) { g_running = 0; g_depth = 0; g_top = MUIS_GLOBALS; save_(); return false; }\n");
    for (uint32_t i = 1; i < e->nfuncs; i++) {          /* the root's come first */
        const uint8_t *f = e->funcs + i * MUI_SC_FUNC;
        const char *name = name_at(e, rd32(f)), *sig = name_at(e, rd32(f + 4));
        if (name[0] == '@' || strchr(sig, 'p') || strstr(sig, "[[")) continue;   /* C can't pass these */
        str(t, "    if (");
        if (f[15]) out(t, "g_screen == %u && ", (unsigned)f[15]);
        out(t, "!strcmp(name, \"%.200s\") && !strcmp(signature, \"", name);
        str(t, sig);
        str(t, "\")) {\n");
        /* the data goes above the frames for this one call */
        int cells = 0, values = 0, blocks = 0;
        for (const char *p = sig + 1; *p; p++) {
            unsigned size = *p == 'c' || *p == 'b' ? 1u : 4u;
            bool is_struct = *p == '{';
            if (is_struct) { sscanf(p + 9, "%4x", &size); p += 13; }
            bool array = p[1] == '[';
            if (array) p++;
            if (array) {
                out(t, "        int32_t a%d = place_(data[%d].data, data[%d].data ? data[%d].count : 0, %uu);\n",
                    cells, blocks, blocks, blocks, size);
                out(t, "        int32_t a%d = (int32_t)(data[%d].data ? data[%d].count : 0);\n", cells + 1, blocks, blocks);
                cells += 2;
                blocks++;
            } else if (is_struct) {
                out(t, "        int32_t a%d = data[%d].data ? place_(data[%d].data, 1, %uu) : INT32_MIN;\n",
                    cells++, blocks, blocks, size);
                blocks++;
            } else {
                out(t, "        int32_t a%d = args[%d];\n", cells++, values++);
            }
        }
        out(t, "        f%u(", (unsigned)i);
        for (int n = 0; n < f[14]; n++) out(t, "%sa%d", n ? ", " : "", n);
        str(t, ");\n        g_top = MUIS_GLOBALS;\n        found = true;\n    }\n");
    }
    str(t, "    save_();\n    g_running = 0;\n    return found;\n}\n\n"
           "bool muis_call(const char *name, const char *signature, const int32_t *args)\n{\n"
           "    if (strpbrk(signature, \"[{\")) return false;\n    return muis_event(name, signature, args, NULL);\n}\n\n"
           "int32_t muis_element(const char *id)\n{\n"
           "    for (size_t off = 0; off < sizeof g_names; off += strlen((const char *)g_names + off) + 1)\n"
           "        if (!strcmp((const char *)g_names + off, id)) return (int32_t)off;\n"
           "    if (strlen(id) >= sizeof g_self) return -1;\n    strcpy(g_self, id);\n    return 0x20000000;\n}\n");
}

/* What the firmware writes for this program */
static bool header(emit_t *e, const mui_sc_input_t *in, text_t *h)
{
    const mui_sc_source_t *board = in->board;
    str(h, header_top);
    if (in->template_count) {
        str(h, "/* You write these, or Studio does. Each adds a copy of a template to the element\n"
               " * `parent_id`, or to the current screen if it is empty, and returns its number, 1 to 4095, or 0. The copy's `id` is \"#<number>\"\n"
               " * and a part's is \"#<number>.<part>\". `muis_event_copy()` returns the number of the copy\n"
               " * where the event that runs started, or 0. */\n");
        for (size_t i = 0; i < in->template_count; i++) out(h, "int muis_add_%s(const char *parent_id);\n", in->templates[i].name);
        str(h, "int muis_event_copy(void);\n\n");
    }
    static const char *const sys_name[MUI_SC_SYS_COUNT] = { "AFTER", "EVERY", "CANCEL", "NAVIGATE", "BACK", "REMOVE",
                                                            "CLEAR", "ADD", "ANIMATE", "FIND", "IS", "SOURCE",
                                                            "STOP", "COPY", "ON", "OFF", "GET", "SET",
                                                            "ITEMS", "POINT_SET", "POINT", "FOCUS", "MILLIS" };
    str(h, "/* What `muis_system()` is asked, as `mui_sc_sys_t` says. */\nenum {");
    for (int i = 0; i < MUI_SC_SYS_COUNT; i++) out(h, " MUIS_SYS_%s,", sys_name[i]);
    str(h, " };\n#define MUIS_SYS_ARGS {");
    for (int i = 0; i < MUI_SC_SYS_COUNT; i++) out(h, " \"%s\",", sys_args[i]);
    str(h, " }\n\n");
    if (board && e->nboards && !board_prototypes(board, h)) return false;
    if (e->assets)
        str(h, "\n/* Your data assets. Find returns a handle, or 0, and size the bytes, or -1 for a\n"
               " * bad handle. Read gets `len` bytes at `offset`, which are inside the asset. */\n"
               "int32_t muis_asset_find(const char *name);\n"
               "int32_t muis_asset_size(int32_t handle);\n"
               "bool muis_asset_read(int32_t handle, uint32_t offset, void *data, uint32_t len);\n");
    str(h, "\n/* You write the ones that your scripts use. */\n"
           "void muis_print(const char *text);\n"
           "bool muis_element_get(const char *id, const char *property, int32_t *number, const char **text);\n"
           "bool muis_element_set(const char *id, const char *property, int32_t number, const char *text);\n"
           "bool muis_load(uint32_t key, void *data, uint32_t size);\n"
           "void muis_save(uint32_t key, const void *data, uint32_t size);\n"
           "bool muis_system(unsigned what, const int32_t *numbers, const char *const *texts, int32_t *result);\n\n"
           "#ifdef __cplusplus\n}\n#endif\n#endif\n");
    return !h->failed;
}

bool mui_sc_emit_c(const mui_sc_input_t *input, mui_sc_c_t *files)
{
    memset(files, 0, sizeof *files);
    mui_sc_input_t in = *input;
    in.check_only = false;
    if (!mui_sc_compile(&in, &files->result)) return false;

    const uint8_t *img = files->result.image;
    emit_t e;
    memset(&e, 0, sizeof e);
    e.image = img;
    e.nfuncs = rd16(img + 6);
    e.nboards = rd16(img + 8);
    e.npersists = rd16(img + 10);
    e.globals = rd32(img + 12);
    e.code_size = rd32(img + 16);
    e.names_size = rd32(img + 20);
    e.lit_size = rd32(img + 32);
    e.nscreens = rd16(img + 36);
    e.funcs = img + MUI_SC_HEADER;
    e.boards = e.funcs + (size_t)e.nfuncs * MUI_SC_FUNC;
    e.persists = e.boards + (size_t)e.nboards * MUI_SC_BOARD;
    e.screens = e.persists + (size_t)e.npersists * MUI_SC_PERSIST;
    e.code = e.screens + (size_t)e.nscreens * MUI_SC_SCREEN;
    e.names = e.code + e.code_size + e.lit_size;

    program(&e);
    text_t h = { 0 };
    bool ok = header(&e, input, &h) && !e.c.failed;
    if (ok) {
        files->header = h.p;
        files->source = e.c.p;
    } else {
        free(h.p);
        free(e.c.p);
        /* there is an image, so the source was right: the only failures left are of memory */
        free(files->result.diags);
        files->result.diags = (mui_sc_diag_t *)calloc(1, sizeof *files->result.diags);
        files->result.diag_count = files->result.error_count = files->result.diags ? 1 : 0;
        if (files->result.diags) {
            files->result.diags[0].line = files->result.diags[0].column = files->result.diags[0].length = 1;
            strcpy(files->result.diags[0].message, "the C export failed: out of memory, or a bad board file");
        }
    }
    return ok;
}

void mui_sc_c_free(mui_sc_c_t *files)
{
    free(files->header);
    free(files->source);
    mui_sc_result_free(&files->result);
    memset(files, 0, sizeof *files);
}
