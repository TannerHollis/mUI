/* SPDX-License-Identifier: Apache-2.0 */
/* The script compiler and its VM: programs that must run, errors that must be
 * reported, traps, persistence, board calls, and damaged input. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mui/mui_sc.h"
#include "mui_sc_xml.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static char out[512];
static void print(const char *t, void *u)
{
    (void)u;
    if (strlen(out) + strlen(t) + 2 < sizeof out) { strcat(out, t); strcat(out, " "); }
}

static uint8_t saved[256];
static uint32_t saved_key, saved_size;
static int saves;
static void save(uint32_t key, const void *data, uint32_t size, void *u)
{
    (void)u;
    saves++;
    saved_key = key;
    saved_size = size;
    if (size <= sizeof saved) memcpy(saved, data, size);
}
static bool load(uint32_t key, void *data, uint32_t size, void *u)
{
    (void)u;
    if (key != saved_key || size != saved_size) return false;
    memcpy(data, saved, size);
    return true;
}

static mui_sc_value_t board_add(mui_sc_vm_t *vm, const mui_sc_value_t *a, void *u)
{
    (void)vm; (void)u;
    mui_sc_value_t r = { (int32_t)((uint32_t)a[0].i + (uint32_t)a[1].i) };    /* damaged input can be large */
    return r;
}

static mui_sc_value_t board_fill(mui_sc_vm_t *vm, const mui_sc_value_t *a, void *u)
{
    (void)u;
    size_t n;
    int32_t *p = (int32_t *)mui_sc_array(vm, a, sizeof *p, &n);
    for (size_t i = 0; p && i < n; i++) p[i] = (int32_t)(i * 10);
    mui_sc_value_t r = { 0 };
    return r;
}

static const mui_sc_board_t add_fn = { "add", "iii", board_add }, fill_fn = { "fill", "vi[", board_fill };
static const mui_sc_board_t *const boards[] = { &add_fn, &fill_fn };
static const mui_sc_hooks_t hooks = { load, save, print, NULL, 100000, NULL, NULL, 0, NULL, NULL, NULL };

static bool compile(const char *src, mui_sc_result_t *r)
{
    mui_sc_source_t unit = { "test", src, strlen(src), 1, 0, NULL };
    mui_sc_input_t in = { 0 };
    in.units = &unit;
    in.unit_count = 1;
    return mui_sc_compile(&in, r);
}

static uint32_t memory[1024];

/* Compiles `src`, runs `main`, and compares what it printed */
static mui_sc_status_t run(const char *src, size_t mem, int line)
{
    mui_sc_result_t r;
    mui_sc_vm_t vm;
    out[0] = 0;
    if (!compile(src, &r)) {
        printf("line %d: %d:%d %s\n", line, r.diags[0].line, r.diags[0].column, r.diags[0].message);
        mui_sc_result_free(&r);
        return MUI_SC_E_IMAGE;
    }
    mui_sc_status_t s = mui_sc_init(&vm, r.image, r.size, memory, mem, boards, 2, &hooks);
    if (s == MUI_SC_OK) s = mui_sc_call(&vm, "main", "v", NULL, NULL);
    mui_sc_result_free(&r);
    return s;
}

#define RUNS(src, expected) do { \
        mui_sc_status_t s_ = run(src, sizeof memory, __LINE__); \
        if (s_ != MUI_SC_OK || strcmp(out, expected)) { \
            printf("FAIL line %d: %s, printed \"%s\"\n", __LINE__, mui_sc_status_text(s_), out); failures++; } \
    } while (0)
#define TRAPS(src, status) do { \
        mui_sc_status_t s_ = run(src, sizeof memory, __LINE__); \
        if (s_ != status) { printf("FAIL line %d: %s\n", __LINE__, mui_sc_status_text(s_)); failures++; } \
    } while (0)

static void test_programs(void)
{
    RUNS("void main() { print(1 + 2 * 3); print((1 + 2) * 3); print(-7 / 2); print(7 % 3); print(1 << 4 | 1); }",
         "7 9 -3 1 17 ");
    RUNS("void main() { int a = 5; a += 3; a *= 2; print(a); print(a++); print(a); print(--a); }", "16 16 17 16 ");
    RUNS("void main() { float f = 1; f = f / 4 + 2 * 1.5; print(f); print((int)(f * 2)); print(f > 3); f++; print(f); }",
         "3.25 6 1 4.25 ");
    RUNS("int fact(int n) { if (n < 2) return 1; return n * fact(n - 1); } void main() { print(fact(6)); }", "720 ");
    RUNS("void main() { later(3); } void later(int n) { print(n); }", "3 ");
    RUNS("struct Point { int x; int y; }; struct Box { char name[6]; Point at; float w[2]; bool on; };\n"
         "Box boxes[3]; Point origin;\n"
         "void move(Point *p, int by) { p->x += by; (*p).y = p->x * 2; }\n"
         "int total(const Box all[]) { int s = 0; for (int i = 0; i < len(all); i++) s += all[i].at.x; return s; }\n"
         "void main() { Box b; strcpy(b.name, \"first\"); b.w[1] = 2.5; b.on = true; move(&b.at, 3);\n"
         " boxes[2] = b; boxes[0].at = b.at; b.at.x = 100; print(boxes[2].name); print(boxes[2].at.y); print(boxes[2].w[1]);\n"
         " print(boxes[2].on); print(total(boxes)); Point p = b.at; print(p.x); p = origin; print(p.x); }",
         "first 6 2.5 1 6 100 0 ");
    RUNS("void swap(int *a, int *b) { int t = *a; *a = *b; *b = t; }\n"
         "int g = 7;\n"
         "void main() { int x = 1; swap(&x, &g); print(x); print(g); int *p; print(p == NULL); p = &x; (*p)++; print(x);\n"
         " print(p != NULL); int v[3] = { 4, 5, 6 }; p = &v[1]; print(*p); const int *q = x > 0 ? p : NULL; print(*q); }",
         "7 1 1 8 1 5 5 ");
    TRAPS("struct P { int a; int b; }; void main() { P *p; print(p->b); }", MUI_SC_E_INDEX);
    TRAPS("void main() { int *p = NULL; *p = 1; }", MUI_SC_E_INDEX);
    RUNS("int g[2][3] = { { 1, 2, 3 }, { 4 } }; char names[3][4] = { \"ab\", \"cde\" };\n"
         "int sum(const int v[][3]) { int s = 0; for (int i = 0; i < len(v); i++) for (int k = 0; k < len(v[i]); k++) s += v[i][k]; return s; }\n"
         "void set(int v[][3]) { v[1][2] = 40; }\n"
         "void main() { print(len(g)); print(len(g[0])); print(sum(g)); set(g); g[1][1]++; print(g[1][1]); print(sum(g));\n"
         " print(names[1]); print(len(names[2])); strcpy(names[2], \"long text\"); print(names[2]);\n"
         " int local[2][2] = { { 7, 8 } }; print(local[0][1] + local[1][1]); }",
         "2 3 10 1 51 cde 4 lon 8 ");
    TRAPS("int g[2][3]; void main() { int i = 2; print(g[i][0]); }", MUI_SC_E_INDEX);
    TRAPS("int g[2][3]; void main() { int i = 3; print(g[0][i]); }", MUI_SC_E_INDEX);
    RUNS("void main() { char t[24]; print(parse_int(\"42\")); print(parse_int(\"  -17 V\")); print(parse_int(\"+5.9\"));\n"
         " print(parse_int(\"x1\")); print(parse_int(\"\")); print(parse_int(\"99999999999\")); print(parse_int(\"-2147483649\"));\n"
         " format(t, \"%d\", -305); print(parse_int(t)); }",
         "42 -17 5 0 0 2147483647 -2147483648 -305 ");
    /* what the compiler refuses about structs and pointers */
    static const char *const refused[] = {
        "int g[2][3]; void f() { print(g); }",
        "int g[2][3]; void f() { print(len(g[0][0])); }",
        "int g[2][3]; void a(int v[]) {} void f() { a(g); }",
        "int g[2][3]; void a(int v[][4]) {} void f() { a(g); }",
        "int g[2][3]; void a(int v[][3]) {} void f() { a(g[0]); }",
        "const int g[2][2] = { { 1 } }; void f() { g[0][0] = 2; }",
        "int g[2][2] = { 1, 2 };",
        "int g[2][2] = { { 1, 2, 3 } };",
        "char n[2][3] = { \"abc\" };",
        "int g[2][2][2];",
        "void f(int n) { int g[n][2]; }",
        "void f(int n) { int g[2][n]; }",
        "char n[2][4]; void f() { strcpy(n, \"a\"); }",
        "board void f(int g[][3]);",
        "void f() { int x = parse_int(3); }",
        "int *g;", "struct P { int a; }; P *p;", "struct P { int *a; };", "struct P { P in; };",
        "int *f() { return NULL; }", "void f() { int x; int **p; }", "void f() { float x; int *p = &x; }",
        "void f() { const int k = 1; int *p = &k; }", "void f(const int *p) { *p = 1; }", "void f() { int x = 1; int *p = &x; p += 1; }",
        "struct P { int a; }; void f(P p) {}", "struct P { int a; }; void f() { P a; P b; print(a == b); }",
        "struct P { int a; }; void f() { P a; a.b = 1; }", "struct P { int a; }; void f() { P a; int x = a; }",
        "board void f(int *p);", "void f() { int x = *3; }", "void f() { int *p; if (p) {} }",
    };
    for (size_t i = 0; i < sizeof refused / sizeof refused[0]; i++) {
        mui_sc_source_t u = { "u", refused[i], strlen(refused[i]), 1, 0, NULL };
        mui_sc_input_t in = { 0 };
        in.units = &u;
        in.unit_count = 1;
        mui_sc_result_t r;
        if (mui_sc_compile(&in, &r)) { printf("FAIL accepted: %s\n", refused[i]); failures++; }
        mui_sc_result_free(&r);
    }
    RUNS("void f(int n) { switch (n) { case 1: print(1); break; case 'a': case -2: print(2); case 3: print(3); break;\n"
         " default: print(9); case 4: print(4); } }\n"
         "void main() { f(1); f(97); f(-2); f(3); f(8); f(4); }", "1 2 3 2 3 3 9 4 4 ");
    RUNS("void main() { for (int i = 0; i < 5; i++) { switch (i) { case 1: continue; case 3: break; default: print(i); }\n"
         " if (i == 3) break; } switch (7) { case 1: print(1); } print(\"end\"); }", "0 2 end ");
    RUNS("void main() { int s = 0; for (int i = 0; i < 10; i++) { if (i == 3) continue; if (i == 7) break; s += i; } print(s);\n"
         " int i = 0; while (i < 3) i++; print(i); do i--; while (i > 0); print(i); }", "18 3 0 ");
    RUNS("void main() { print(0 || 2); print(1 && 0); print(!5); print(3 > 2 ? 10 : 20); int x = 0; if (x != 0 && 1 / x) print(9); }",
         "1 0 0 10 ");
    RUNS("int sum(const int a[]) { int s = 0; for (int i = 0; i < len(a); i++) s += a[i]; return s; }\n"
         "int g[4] = { 1, 2, 3, 4 };\n"
         "void main() { int a[3] = { 5, 6 }; print(sum(g)); print(sum(a)); g[2] += 10; print(g[2]); }", "10 11 13 ");
    RUNS("void bump(int a[]) { a[0]++; } void main() { int n = 4; for (int k = 0; k < 200; k++) { int v[n * 2]; v[7] = k; }\n"
         " int w[n]; bump(w); print(w[0]); print(len(w)); }", "1 4 ");
    RUNS("char g[] = \"hi\";\n"
         "void main() { char s[8] = \"ab\"; strcat(s, g); print(s); print(strlen(s)); strcpy(s, \"a long text\"); print(s);\n"
         " print(strcmp(s, \"a long \")); print(strcmp(\"a\", \"b\")); s[1] = 0; print(s); s[0] = 'z'; print(s); }",
         "abhi 4 a long  0 -1 a z ");
    RUNS("int next() { static int n = 10; return n++; } void main() { next(); next(); print(next()); }", "12 ");
    RUNS("board int add(int a, int b); board void fill(int a[]);\n"
         "void main() { print(add(2, 40)); int a[3]; fill(a); print(a[2]); }", "42 20 ");
    RUNS("void main() { char c = 'a'; c += 2; print((int)c); c = 255; c++; print((int)c); bool b = true; print(b); }",
         "99 0 1 ");
    RUNS("void main() { float x = 3e9; print((int)x); int big = 2147483647; big++; print(big); int m = big / -1; print(m); }",
         "2147483647 -2147483648 -2147483648 ");
    /* the floats that comparisons and conversions on bits can get wrong */
    static const char c[] = "void c(float a, float b) { print(a == b); print(a != b); print(a < b); print(a <= b); print(a > b); print(a >= b); }\n";
    char s[600];
#define COMPARES(a, b, expected) do { \
        snprintf(s, sizeof s, "%svoid main() { float z = 0; float inf = 1 / z; float nan = z / z; float tiny = 1e-38 / 1000; " \
                 "z = z + tiny - tiny; inf = inf; nan = nan; c(%s, %s); }", c, a, b); \
        RUNS(s, expected); } while (0)
    COMPARES("nan", "nan", "0 1 0 0 0 0 ");
    COMPARES("nan", "1.0", "0 1 0 0 0 0 ");
    COMPARES("-inf", "nan", "0 1 0 0 0 0 ");
    COMPARES("z", "-z", "1 0 0 1 0 1 ");
    COMPARES("inf", "inf", "1 0 0 1 0 1 ");
    COMPARES("-inf", "inf", "0 1 1 1 0 0 ");
    COMPARES("inf", "3e38", "0 1 0 0 1 1 ");
    COMPARES("tiny", "z", "0 1 0 0 1 1 ");
    COMPARES("-tiny", "-z", "0 1 1 1 0 0 ");
    COMPARES("-tiny", "tiny", "0 1 1 1 0 0 ");
    COMPARES("-2.5", "-1.5", "0 1 1 1 0 0 ");
    RUNS("void main() { float z = 0; float inf = 1 / z; float nan = z / z; print((int)nan); print((int)inf); print((int)-inf); print((int)-2.9);\n"
         " print(nan); print(inf); print(-inf); print(-z); print(inf - inf); print(1 - nan); print(5 - inf); print(-0.0004); }",
         "0 2147483647 -2147483648 -2 nan big -big 0 nan nan -big -0 ");
    RUNS("void main() { char s[60]; format(s, \"%.0f %.1f %.6f %f\", 2.5, 0.96, 0.1, 9.9996); print(s);\n"
         " format(s, \"%f %.2f %f\", 4294967040.0, 4294966784.0, 16777217.5); print(s); }",
         "3 1.0 0.100000 10 big 4294966784.00 16777218 ");
}

static void test_traps(void)
{
    TRAPS("void main() { int a[4]; int i = 4; a[i] = 1; }", MUI_SC_E_INDEX);
    TRAPS("void main() { int a[4]; int i = -1; a[i] = 1; }", MUI_SC_E_INDEX);
    TRAPS("void main() { int n = 100000; int a[n]; }", MUI_SC_E_STACK);
    TRAPS("void main() { int n = -1; char a[n]; }", MUI_SC_E_STACK);
    TRAPS("void r() { r(); } void main() { r(); }", MUI_SC_E_STACK);
    TRAPS("void main() { int z = 0; print(1 / z); }", MUI_SC_E_DIVIDE);
    TRAPS("void main() { while (true) {} }", MUI_SC_E_STEPS);

    /* a trap keeps the line, and the VM runs the next call */
    mui_sc_result_t r;
    mui_sc_vm_t vm;
    CHECK(compile("int n;\nvoid bad() {\n int a[2];\n a[n + 5] = 1;\n}\nint good(int x) { n++; return x + n; }", &r));
    CHECK(mui_sc_init(&vm, r.image, r.size, memory, sizeof memory, NULL, 0, &hooks) == MUI_SC_OK);
    CHECK(mui_sc_call(&vm, "bad", "v", NULL, NULL) == MUI_SC_E_INDEX && vm.fault_line == 4);
    mui_sc_value_t arg = { 40 }, result = { 0 };
    CHECK(mui_sc_call(&vm, "good", "ii", &arg, &result) == MUI_SC_OK && result.i == 41);
    CHECK(mui_sc_call(&vm, "good", "vi", &arg, NULL) == MUI_SC_E_NAME);
    CHECK(mui_sc_call(&vm, "none", "v", NULL, NULL) == MUI_SC_E_NAME);
    mui_sc_result_free(&r);
}

static void test_persist(void)
{
    mui_sc_result_t r;
    mui_sc_vm_t vm;
    CHECK(compile("persist int level = 5; void up() { level++; print(level); } void look() { print(level); }", &r));
    saved_size = 0;
    saves = 0;
    out[0] = 0;
    CHECK(mui_sc_init(&vm, r.image, r.size, memory, sizeof memory, NULL, 0, &hooks) == MUI_SC_OK);
    CHECK(mui_sc_call(&vm, "look", "v", NULL, NULL) == MUI_SC_OK && saves == 0);    /* unchanged: not saved */
    CHECK(mui_sc_call(&vm, "up", "v", NULL, NULL) == MUI_SC_OK && saves == 1 && saved_size == 4);
    CHECK(mui_sc_init(&vm, r.image, r.size, memory, sizeof memory, NULL, 0, &hooks) == MUI_SC_OK);  /* a restart */
    CHECK(mui_sc_call(&vm, "look", "v", NULL, NULL) == MUI_SC_OK);
    CHECK(!strcmp(out, "5 6 6 "));
    mui_sc_result_free(&r);
}

static void test_errors(void)
{
    static const struct { const char *src; int line, column; const char *text; } cases[] = {
        { "void main() { x = 1; }", 1, 15, "isn't declared" },
        { "void main() {\n int a = 1\n a = 2;\n}", 2, 11, "expected `;`" },
        { "void main() { int a = 1.5; }", 1, 23, "without a cast" },
        { "void main() { const int a = 1; a = 2; }", 1, 34, "read-only" },
        { "void f(int a[]) {} void main() { f(\"x\"); }", 1, 36, "expected an array of int" },
        { "void f(int a) {} void main() { f(); }", 1, 34, "takes 1 arguments" },
        { "void main() { break; }", 1, 15, "belongs in a loop" },
        { "int f() { return; }", 1, 17, "return a value" },
        { "int *p;", 1, 6, "a pointer or an element lives only in a local variable or a parameter" },
        { "int a; int a;", 1, 12, "declared twice" },
        { "void main() { \"abc }", 1, 15, "closing quote" },
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        mui_sc_result_t r;
        bool ok = compile(cases[i].src, &r);
        if (ok || !r.diag_count || r.image || r.diags[0].line != cases[i].line || r.diags[0].column != cases[i].column
            || !strstr(r.diags[0].message, cases[i].text)) {
            printf("FAIL error case %u: %d:%d %s\n", (unsigned)i, r.diag_count ? r.diags[0].line : 0,
                   r.diag_count ? r.diags[0].column : 0, r.diag_count ? r.diags[0].message : "(none)");
            failures++;
        }
        mui_sc_result_free(&r);
    }
    /* a function for an event must have the event's parameters */
    {
        mui_sc_result_t e;
        CHECK(compile("event void hot(float c); void hot(float c) { print(c); }", &e));
        mui_sc_result_free(&e);
        CHECK(!compile("event void hot(float c); void hot(int c) { print(c); }", &e) && e.error_count == 1);
        mui_sc_result_free(&e);
    }
    /* more than one error comes back, and the board unit and a second block are named */
    mui_sc_source_t board = { "board", "board int add(int a, int b);", 28, 1, 0, NULL };
    mui_sc_source_t units[] = { { "a", "void main() { add(1); y = 2; }", 30, 1, 0, NULL },
                                { "b", "void g() { z(); }", 17, 20, 0, NULL } };
    mui_sc_input_t in = { units, 2, &board, true, NULL, 0 };
    mui_sc_result_t r;
    CHECK(!mui_sc_compile(&in, &r) && r.diag_count == 3);
    CHECK(r.diag_count == 3 && r.diags[0].unit == 0 && r.diags[2].unit == 1 && r.diags[2].line == 20);
    mui_sc_result_free(&r);
    units[0].text = "void main() { print(add(1, 2)); }";
    units[0].len = strlen(units[0].text);
    in.unit_count = 1;
    CHECK(mui_sc_compile(&in, &r) && !r.image && !r.diag_count);    /* check only */
    mui_sc_result_free(&r);
}

/* The root script and two screens */
static void test_scopes(void)
{
    static const char root[] = "static int total; int hits(void) { return total; } void tick() { total++; print(total); }";
    static const char one_a[] = "int n = 5; static int kept; int a[2];";
    static const char one_b[] = "void show() { n++; kept++; a[0]++; print(n); print(kept); print(a[0]); print(hits()); } void tick() { print(-1); }";
    static const char two[] = "persist int n; void show() { n++; print(n); }";
    mui_sc_source_t units[] = {
        { "one/a", one_a, sizeof one_a - 1, 1, 1, "one" }, { "root", root, sizeof root - 1, 1, 0, NULL },
        { "two", two, sizeof two - 1, 1, 2, "two" }, { "one/b", one_b, sizeof one_b - 1, 1, 1, "one" },
    };
    mui_sc_input_t in = { units, 4, NULL, false, NULL, 0 };
    mui_sc_result_t r;
    mui_sc_vm_t vm;
    CHECK(mui_sc_compile(&in, &r) && r.error_count == 0 && r.diag_count == 1 && r.diags[0].warning && r.diags[0].unit == 1);
    if (!r.image) return;
    saved_size = 0;
    out[0] = 0;
    CHECK(mui_sc_init(&vm, r.image, r.size, memory, sizeof memory, NULL, 0, &hooks) == MUI_SC_OK);
    CHECK(mui_sc_call(&vm, "show", "v", NULL, NULL) == MUI_SC_E_NAME);          /* no screen yet */
    CHECK(mui_sc_enter(&vm, 1) == MUI_SC_OK);
    CHECK(mui_sc_call(&vm, "show", "v", NULL, NULL) == MUI_SC_OK);
    CHECK(mui_sc_call(&vm, "tick", "v", NULL, NULL) == MUI_SC_OK);              /* the root's, then the screen's */
    CHECK(mui_sc_call(&vm, "show", "v", NULL, NULL) == MUI_SC_OK);
    CHECK(!strcmp(out, "6 1 1 0 1 -1 7 2 2 1 "));
    out[0] = 0;
    CHECK(mui_sc_enter(&vm, 2) == MUI_SC_OK && mui_sc_call(&vm, "show", "v", NULL, NULL) == MUI_SC_OK);
    CHECK(mui_sc_enter(&vm, 1) == MUI_SC_OK && mui_sc_call(&vm, "show", "v", NULL, NULL) == MUI_SC_OK);
    CHECK(!strcmp(out, "1 6 3 1 1 "));          /* `n` and the array start again, `static` and the root don't */
    CHECK(mui_sc_call(&vm, "@enter", "v", NULL, NULL) == MUI_SC_E_NAME);
    mui_sc_result_free(&r);

    /* a screen doesn't see another, and the root sees no screen */
    static const char *const wrong[] = { "void f() { n = 1; }", "void f() { show(); }" };
    for (int screen = 0; screen <= 2; screen += 2)
        for (int i = 0; i < 2; i++) {
            mui_sc_source_t u[] = { { "one", "int n; void show() {}", 21, 1, 1, "one" },
                                    { "x", wrong[i], strlen(wrong[i]), 1, screen, "x" } };
            mui_sc_input_t bad = { u, 2, NULL, true, NULL, 0 };
            CHECK(!mui_sc_compile(&bad, &r) && r.error_count == 1 && r.diags[0].unit == 1);
            mui_sc_result_free(&r);
        }
}

static uint32_t get32(const uint8_t *p) { return p[0] | (p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24); }
static void put32(uint8_t *p, uint32_t v) { for (int b = 0; b < 4; b++) p[b] = (uint8_t)(v >> (8 * b)); }
static uint32_t crc_of(const uint8_t *p, size_t n)
{
    uint32_t c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *p++;
        for (int b = 0; b < 8; b++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u)));
    }
    return ~c;
}

/* Puts the CRCs of a damaged image right, so that the damage gets to the VM. The
 * layout comes from the good image. */
static void fix_crcs(uint8_t *bad, const uint8_t *good, size_t size)
{
    size_t resident = get32(good + 24);
    size_t at = 40 + (size_t)(good[6] | (good[7] << 8)) * 16 + (size_t)(good[8] | (good[9] << 8)) * 8 +
                (size_t)(good[10] | (good[11] << 8)) * 12;
    for (int i = 0; i < (good[36] | (good[37] << 8)); i++, at += 20) {
        uint32_t off = get32(good + at + 4), n = get32(good + at + 8) + get32(good + at + 12);
        if (off <= size && n <= size - off) put32(bad + at + 16, crc_of(bad + off, n));
    }
    put32(bad + 28, crc_of(bad + 32, resident - 32));
}

/* An image in storage: the first part is in memory, and each screen's code comes on demand */
static const uint8_t *storage;
static size_t storage_size, last_read;
static bool storage_read(uint32_t offset, void *data, uint32_t size, void *u)
{
    (void)u;
    if (offset > storage_size || size > storage_size - offset) return false;
    memcpy(data, storage + offset, size);
    last_read = size;
    return true;
}

static void test_split(void)
{
    static const char root[] = "char who[8] = \"root\"; void say(const char t[]) { print(t); print(who); }";
    static const char one[] = "static char keep[8] = \"kept\"; char mine[] = \"one\";\n"
                              "void show() { say(\"first screen\"); say(mine); print(keep); keep[0]++; }";
    static const char two[] = "void show() { say(\"two\"); }";
    mui_sc_source_t units[] = { { "root", root, sizeof root - 1, 1, 0, NULL }, { "one", one, sizeof one - 1, 1, 1, "one" },
                                { "two", two, sizeof two - 1, 1, 2, "two" } };
    mui_sc_input_t in = { units, 3, NULL, false, NULL, 0 };
    mui_sc_result_t r;
    mui_sc_vm_t vm;
    CHECK(mui_sc_compile(&in, &r));
    if (!r.image) return;
    uint32_t resident = mui_sc_resident_size(r.image), buffer = mui_sc_code_buffer_size(r.image);
    CHECK(resident >= MUI_SC_HEADER_SIZE && resident < r.size && buffer && buffer < r.size - resident);

    uint8_t *first = (uint8_t *)malloc(resident), *code = (uint8_t *)malloc(buffer);
    memcpy(first, r.image, resident);           /* and nothing after it, so a stray read is caught */
    storage = r.image;
    storage_size = r.size;
    mui_sc_hooks_t h = { NULL, NULL, print, NULL, 10000, storage_read, code, buffer, NULL, NULL };
    out[0] = 0;
    CHECK(mui_sc_init(&vm, first, resident, memory, sizeof memory, NULL, 0, &h) == MUI_SC_OK);
    for (int round = 0; round < 2; round++) {
        CHECK(mui_sc_enter(&vm, 1) == MUI_SC_OK && mui_sc_call(&vm, "show", "v", NULL, NULL) == MUI_SC_OK);
        CHECK(mui_sc_enter(&vm, 2) == MUI_SC_OK && last_read < r.size - resident);
        CHECK(mui_sc_call(&vm, "show", "v", NULL, NULL) == MUI_SC_OK);
    }
    CHECK(!strcmp(out, "first screen root one root kept two root first screen root one root lept two root "));
    CHECK(mui_sc_enter(&vm, 7) == MUI_SC_OK && mui_sc_call(&vm, "show", "v", NULL, NULL) == MUI_SC_E_NAME);
    CHECK(mui_sc_enter(&vm, 0) == MUI_SC_OK && mui_sc_call(&vm, "show", "v", NULL, NULL) == MUI_SC_E_NAME);

    vm.hooks.code_size = 1;                      /* too small a buffer, and damaged storage */
    CHECK(mui_sc_enter(&vm, 1) == MUI_SC_E_MEMORY && mui_sc_call(&vm, "show", "v", NULL, NULL) == MUI_SC_E_NAME);
    vm.hooks.code_size = buffer;
    r.image[resident] ^= 1;
    CHECK(mui_sc_enter(&vm, 1) == MUI_SC_E_IMAGE);
    r.image[resident] ^= 1;
    storage_size = resident;
    CHECK(mui_sc_enter(&vm, 1) == MUI_SC_E_IMAGE);
    free(first);
    free(code);
    mui_sc_result_free(&r);
}

/* A missing board function, damaged images, and cut or random source must not crash */
static void test_damage(void)
{
    static const char src[] =
        "board int add(int a, int b);\n"
        "persist int p[3] = {1,2,3}; char name[] = \"n\";\n"
        "int sum(const int a[]) { int s = 0; for (int i = 0; i < len(a); i++) s += a[i]; return s; }\n"
        "void main() { int n = 3; int v[n]; v[1] = add(sum(p), 2); p[0] += v[1]; print(name); if (p[0] > 2 && n) print(sum(v)); }";
    mui_sc_result_t r;
    mui_sc_vm_t vm;
    static const char screen[] = "char t[] = \"s\"; void show() { int a[2]; a[1] = add(1, 2); print(t); print(a[1]); print(\"x\"); }";
    mui_sc_source_t both[] = { { "root", src, sizeof src - 1, 1, 0, NULL }, { "s", screen, sizeof screen - 1, 1, 1, "s" } };
    mui_sc_input_t input = { both, 2, NULL, false, NULL, 0 };
    CHECK(mui_sc_compile(&input, &r));
    CHECK(mui_sc_init(&vm, r.image, r.size, memory, sizeof memory, NULL, 0, &hooks) == MUI_SC_E_BOARD);
    CHECK(mui_sc_init(&vm, r.image, r.size, memory, 8, boards, 2, &hooks) == MUI_SC_E_MEMORY);
    /* a firmware whose function has the name and other types is refused */
    static const mui_sc_board_t other = { "add", "iff", board_add };
    static const mui_sc_board_t *const stale[] = { &other, &fill_fn };
    CHECK(mui_sc_init(&vm, r.image, r.size, memory, sizeof memory, stale, 2, &hooks) == MUI_SC_E_BOARD);
    CHECK(mui_sc_init(&vm, r.image, r.size - 1, memory, sizeof memory, boards, 2, &hooks) == MUI_SC_E_IMAGE);

    srand(1);
    uint8_t *bad = (uint8_t *)malloc(r.size);
    for (int i = 0; bad && i < 20000; i++) {
        memcpy(bad, r.image, r.size);
        for (int k = 1 + rand() % 4; k; k--) bad[rand() % r.size] = (uint8_t)rand();
        fix_crcs(bad, r.image, r.size);
        out[0] = 0;
        mui_sc_hooks_t h = { NULL, NULL, print, NULL, 2000, NULL, NULL, 0, NULL, NULL };
        if (mui_sc_init(&vm, bad, r.size, memory, sizeof memory, boards, 2, &h) == MUI_SC_OK) {
            mui_sc_call(&vm, "main", "v", NULL, NULL);
            if (mui_sc_enter(&vm, 1) == MUI_SC_OK) mui_sc_call(&vm, "show", "v", NULL, NULL);
        }
    }
    free(bad);
    mui_sc_result_free(&r);

    for (size_t n = 0; n < sizeof src; n++) {       /* every prefix, as while someone types */
        mui_sc_source_t unit = { "t", src, n, 1, (int)(n % 3), NULL };
        mui_sc_input_t in = { &unit, 1, NULL, false, NULL, 0 };
        mui_sc_compile(&in, &r);
        mui_sc_result_free(&r);
    }
    static const char *const bits[] = { "int", "x", "(", ")", "{", "}", "[", "]", ";", "=", "+", "1", "for", "if", "else",
                                        "return", "\"s\"", "static", "persist", "board", ",", "?", ":", "&&", "++", "float" };
    for (int i = 0; i < 20000; i++) {
        char text[600] = "";
        for (int k = rand() % 60; k; k--) { strcat(text, bits[rand() % 26]); strcat(text, " "); }
        compile(text, &r);
        mui_sc_result_free(&r);
    }
}

/* Elements: members, handlers that take the element, and the list from markup */
static struct { const char *id; int32_t value, hidden; char text[80]; } el[2] = { { "status", 0, 0, "" }, { "level", 7, 0, "" } };

static int find_el(const char *id) { return !strcmp(id, "status") ? 0 : !strcmp(id, "level") ? 1 : -1; }

static bool el_get(const char *id, const char *property, int32_t *number, const char **text, void *u)
{
    (void)u;
    int i = find_el(id);
    if (i < 0) return false;
    if (!strcmp(property, "value")) *number = el[i].value;
    else if (!strcmp(property, "hidden")) *number = el[i].hidden;
    else if (!strcmp(property, "text")) *text = el[i].text;
    else return false;
    return true;
}

static bool el_set(const char *id, const char *property, int32_t number, const char *text, void *u)
{
    (void)u;
    int i = find_el(id);
    if (i < 0) return false;
    if (!strcmp(property, "value")) el[i].value = number;
    else if (!strcmp(property, "hidden")) el[i].hidden = number;
    else if (!strcmp(property, "text")) snprintf(el[i].text, sizeof el[i].text, "%s", text);
    else return false;
    return true;
}

static bool compile_screen(const char *src, const mui_sc_elements_t *elements, mui_sc_result_t *r)
{
    mui_sc_source_t unit = { "screen", src, strlen(src), 1, 1, "home" };
    mui_sc_input_t in = { 0 };
    in.units = &unit;
    in.unit_count = 1;
    in.elements = elements->list;
    in.element_count = elements->count;
    return mui_sc_compile(&in, r);
}

static void test_elements(void)
{
    static const char text[] = "<mui><label id=\"status\"/><panel><slider id=\"level\"/></panel><label id=\"gone\"/></mui>";
    mui_sc_elements_t elements = { 0 };
    CHECK(mui_sc_elements_from_xml(text, sizeof text - 1, 1, &elements));
    CHECK(elements.count == 3 && !strcmp(elements.list[1].id, "level") && !strcmp(elements.list[1].tag, "slider"));

    mui_sc_result_t r;
    static const char *const wrong[] = {
        "void f(void) { status->value = 1; }", "void f(void) { level.text = \"a\"; }", "void f(void) { status->nothing = 1; }",
        "void f(void) { int n = status + 1; }", "void f(void) { nowhere.x = 1; }",
        "void g(button *b) {} void f(void) { g(status); }", "void f(label *s) { s = status; }",
        "void f(void) { status.text += \"a\"; }", "static int n = level.value;",
    };
    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
        CHECK(!compile_screen(wrong[i], &elements, &r) && r.error_count);
        mui_sc_result_free(&r);
    }

    CHECK(compile_screen("void set(label *l, const char t[]) { l->text = t; }\n"
                         "void main(void) {\n"
                         "  level.value += 3; level->hidden = level.value > 5;\n"
                         "  set(status, \"ten\"); char copy[8]; strcpy(copy, status.text); print(copy); print(level.value);\n"
                         "}\n"
                         "void on_change(slider *self) { self->value = self.value * 2; }\n"
                         "void broken(void) { gone.x = 1; }\n", &elements, &r));
    mui_sc_hooks_t h = hooks;
    h.get = el_get;
    h.set = el_set;
    mui_sc_vm_t vm;
    CHECK(mui_sc_init(&vm, r.image, r.size, memory, sizeof memory, boards, 2, &h) == MUI_SC_OK);
    CHECK(mui_sc_enter(&vm, 1) == MUI_SC_OK);
    out[0] = 0;
    CHECK(mui_sc_call(&vm, "main", "v", NULL, NULL) == MUI_SC_OK);
    CHECK(el[1].value == 10 && el[1].hidden == 1 && !strcmp(el[0].text, "ten") && !strcmp(out, "ten 10 "));
    mui_sc_value_t self;
    CHECK(!mui_sc_element(&vm, "an_id_that_is_much_too_long_to_keep", &self));
    CHECK(mui_sc_element(&vm, "level", &self));
    CHECK(mui_sc_signature(&vm, "on_change") && !strcmp(mui_sc_signature(&vm, "on_change"), "ve"));
    CHECK(!mui_sc_signature(&vm, "absent"));
    CHECK(mui_sc_call(&vm, "on_change", "ve", &self, NULL) == MUI_SC_OK && el[1].value == 20);
    CHECK(mui_sc_call(&vm, "broken", "v", NULL, NULL) == MUI_SC_E_ELEMENT);
    mui_sc_result_free(&r);
    mui_sc_elements_free(&elements);
}

/* The symbol list for editors, also from a source with errors */
static const mui_sc_symbol_t *symbol(const mui_sc_symbols_t *s, const char *name)
{
    for (size_t i = 0; i < s->count; i++)
        if (!strcmp(s->list[i].name, name)) return &s->list[i];
    return NULL;
}

static void test_symbols(void)
{
    static const char src[] = "int total[3];\nfloat mean(const int v[], button *b) { char c = 'a'; return 0; }\n"
                              "event void hot(float c);\nvoid broken( { nonsense\n";
    static const char decl[] = "board int adc(int channel);";
    mui_sc_source_t unit = { "u", src, sizeof src - 1, 1, 0, NULL }, board = { "b", decl, sizeof decl - 1, 1, 0, NULL };
    mui_sc_input_t in = { 0 };
    in.units = &unit;
    in.unit_count = 1;
    in.board = &board;
    mui_sc_symbols_t s;
    CHECK(mui_sc_symbols(&in, &s) && s.result.error_count);
    const mui_sc_symbol_t *p = symbol(&s, "total");
    CHECK(p && p->kind == MUI_SC_SYM_VARIABLE && !strcmp(p->type, "int[3]") && p->line == 1);
    p = symbol(&s, "mean");
    CHECK(p && p->kind == MUI_SC_SYM_FUNCTION && !strcmp(p->type, "float mean(const int v[], button *b)"));
    p = symbol(&s, "c");
    CHECK(p && !strcmp(p->function, "mean") && !strcmp(p->type, "char"));
    CHECK(symbol(&s, "adc") && symbol(&s, "adc")->kind == MUI_SC_SYM_BOARD && symbol(&s, "hot")->kind == MUI_SC_SYM_EVENT);
    mui_sc_symbols_free(&s);
    /* every cut of a source, for a list that ends in the middle */
    for (size_t n = 0; n < sizeof src; n++) {
        unit.len = n;
        CHECK(mui_sc_symbols(&in, &s));
        mui_sc_symbols_free(&s);
    }
}

int main(void)
{
    test_programs();
    test_elements();
    test_symbols();
    test_traps();
    test_persist();
    test_scopes();
    test_split();
    test_errors();
    test_damage();
    printf(failures ? "%d failures\n" : "sc: all passed\n", failures);
    return failures != 0;
}
