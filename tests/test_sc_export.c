/* SPDX-License-Identifier: Apache-2.0 */
/* Runs one program in the VM and as exported C, and compares what each does. */
#include <stdio.h>
#include <string.h>

#include "mui/mui_sc.h"
#include "mui_sc_xml.h"
#include "muis_scripts.h"
#include "board_api.h"     /* the VM's glue, generated: both headers in one file */

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

/* everything that the program does goes into one log */
static char logged[2048];
static void put(const char *a, const char *b)
{
    size_t n = strlen(logged);
    snprintf(logged + n, sizeof logged - n, "%s%s;", a, b);
}

static int32_t level, hidden;
static char status[64];
static uint32_t saved[4];
static int saves;

void muis_print(const char *text) { put("", text); }
static char part_text[16];          /* the `text` of the one part that the test reads */
bool muis_element_get(const char *id, const char *property, int32_t *number, const char **text)
{
    if (id[0] == '#') { put("get ", id); *text = part_text; return true; }
    if (!strcmp(id, "ask") && !strcmp(property, "choice")) *number = 1;
    else if (!strcmp(id, "memo") && !strcmp(property, "text")) *text = "m";
    else if (!strcmp(id, "level") && !strcmp(property, "value")) *number = level;
    else if (!strcmp(id, "go") && !strcmp(property, "hidden")) *number = hidden;
    else if (!strcmp(id, "status") && !strcmp(property, "text")) *text = status;
    else return false;
    return true;
}
bool muis_element_set(const char *id, const char *property, int32_t number, const char *text)
{
    put("set ", id);
    if (id[0] == '#') { if (text) snprintf(part_text, sizeof part_text, "%s", text); return true; }
    if (!strcmp(property, "x") || !strcmp(id, "memo")) return true;
    if (!strcmp(id, "level")) level = number;
    else if (!strcmp(id, "go")) hidden = number;
    else if (!strcmp(id, "status") && text) snprintf(status, sizeof status, "%s", text);
    else return false;
    (void)property;
    return true;
}
bool muis_load(uint32_t key, void *data, uint32_t size) { (void)key; (void)data; (void)size; return false; }
void muis_save(uint32_t key, const void *data, uint32_t size) { (void)key; if (size == 4) memcpy(saved, data, 4); saves++; }

void board_read_all(int32_t *out, size_t out_len) { for (size_t i = 0; i < out_len; i++) out[i] = (int32_t)(40 + i); }
float board_scale(float value, bool twice, char unit) { return twice && unit == 'x' ? value * 2 : value; }
void board_note(const char *text, size_t text_len) { (void)text_len; put("note ", text); }

void board_log_cell(const board_Cell_t *c) { put("cell ", c ? c->tag : "none"); }
void board_log_cells(const board_Cell_t *all, size_t n) { char t[32]; snprintf(t, sizeof t, "%u %s", (unsigned)n, all[2].tag); put("cells ", t); }

bool muis_system(unsigned what, const int32_t *numbers, const char *const *texts, int32_t *result)
{
    char line[96];
    snprintf(line, sizeof line, "%u %ld %ld %ld %s %s", what, (long)numbers[0], (long)numbers[1], (long)numbers[2], texts[0], texts[1]);
    put("sys ", line);
    if (what == MUIS_SYS_FIND) *result = !strcmp(texts[0], "level");
    else if (what == MUIS_SYS_IS) *result = numbers[0] == 8;     /* only `value` */
    else *result = 1;
    return true;
}
/* the templates of the C export: the same questions, so that the two logs match */
int muis_add_Row(const char *parent_id)
{
    const int32_t numbers[3] = { 0, 0, 0 };
    const char *const texts[2] = { parent_id, "Row" };
    int32_t result = 0;
    muis_system(MUIS_SYS_ADD, numbers, texts, &result);
    return 7;
}
int muis_event_copy(void)
{
    const int32_t numbers[3] = { 0, 0, 0 };
    const char *const texts[2] = { "", "" };
    int32_t result = 0;
    muis_system(MUIS_SYS_COPY, numbers, texts, &result);
    return 3;
}
static bool vm_system(unsigned what, const int32_t *numbers, const char *const *texts, int32_t *result, void *u)
{
    (void)u;
    const bool ok = muis_system(what, numbers, texts, result);
    if (what == MUI_SC_SYS_ADD) *result = 7;
    if (what == MUI_SC_SYS_COPY) *result = 3;
    return ok;
}

/* one data asset, "cal" */
static const uint8_t cal[] = { 0x34, 0x12, 0xFE, 0xFF, 0x78, 0x56, 0x34, 0x12, 'h', 'e', 'l', 'l', 'o' };
int32_t muis_asset_find(const char *name) { return strcmp(name, "cal") ? 0 : 1; }
int32_t muis_asset_size(int32_t h) { return h == 1 ? (int32_t)sizeof cal : -1; }
bool muis_asset_read(int32_t h, uint32_t offset, void *data, uint32_t len)
{
    if (h != 1 || offset > sizeof cal || len > sizeof cal - offset) return false;
    memcpy(data, cal + offset, len);
    return true;
}
static int32_t vm_find(const char *n, void *u) { (void)u; return muis_asset_find(n); }
static int32_t vm_size(int32_t h, void *u) { (void)u; return muis_asset_size(h); }
static bool vm_read(int32_t h, uint32_t o, void *d, uint32_t n, void *u) { (void)u; return muis_asset_read(h, o, d, n); }

static void vm_print(const char *t, void *u) { (void)u; muis_print(t); }
static bool vm_get(const char *id, const char *p, int32_t *n, const char **t, void *u) { (void)u; return muis_element_get(id, p, n, t); }
static bool vm_set(const char *id, const char *p, int32_t n, const char *t, void *u) { (void)u; return muis_element_set(id, p, n, t); }
static void vm_save(uint32_t k, const void *d, uint32_t s, void *u) { (void)u; muis_save(k, d, s); }

static char *slurp(const char *name, size_t *len)
{
    static char pool[16384];
    static size_t used;
    char path[512];
    snprintf(path, sizeof path, "%s/%s", SOURCE_DIR, name);
    FILE *f = fopen(path, "rb");
    CHECK(f != NULL);
    char *text = pool + used;
    *len = f ? fread(text, 1, sizeof pool - used, f) : 0;
    used += *len;
    if (f) fclose(f);
    return text;
}

int main(void)
{
    mui_sc_source_t units[3] = { { "global", NULL, 0, 1, 0, NULL }, { "home", NULL, 0, 1, 1, NULL } };
    mui_sc_source_t board = { "board", NULL, 0, 1, 0, NULL };
    units[0].text = slurp("global.muis", &units[0].len);
    units[1].text = slurp("home.muis", &units[1].len);
    units[1].screen_name = "home";
    board.text = slurp("board.muis", &board.len);
    size_t text_len;
    const char *text = slurp("home.screen", &text_len);
    mui_sc_elements_t elements;
    memset(&elements, 0, sizeof elements);
    CHECK(mui_sc_elements_from_xml(text, text_len, 1, &elements));
    mui_sc_source_t row = { "row", NULL, 0, 1, 0, NULL, "Row" };
    row.text = slurp("row.muis", &row.len);
    units[2] = row;
    size_t row_len;
    const char *row_text = slurp("row.screen", &row_len);
    static mui_sc_elements_t parts;
    char tag[32];
    CHECK(mui_sc_template_from_xml(row_text, row_len, tag, &parts) && !strcmp(tag, "panel") && parts.count == 2);
    const mui_sc_template_t templates[] = { { "Row", tag, parts.list, parts.count } };
    mui_sc_input_t in;
    memset(&in, 0, sizeof in);
    in.units = units;
    in.unit_count = 3;
    in.templates = templates;
    in.template_count = 1;
    in.board = &board;
    in.elements = elements.list;
    in.element_count = elements.count;
    mui_sc_result_t r;
    CHECK(mui_sc_compile(&in, &r));
    for (size_t i = 0; i < r.diag_count; i++) printf("%d %d:%d %s\n", r.diags[i].unit, r.diags[i].line, r.diags[i].column, r.diags[i].message);
    if (!r.image) return 1;

    static uint32_t memory[1024];
    mui_sc_hooks_t hooks;
    memset(&hooks, 0, sizeof hooks);
    hooks.print = vm_print;
    hooks.get = vm_get;
    hooks.set = vm_set;
    hooks.save = vm_save;
    hooks.sys = vm_system;
    hooks.asset_find = vm_find;
    hooks.asset_size = vm_size;
    hooks.asset_read = vm_read;

    /* the same steps, twice: the VM's log, then the C's */
    static char got_signature[64];
    static char from_vm[sizeof logged];
    mui_sc_vm_t vm;
    CHECK(mui_sc_init(&vm, r.image, r.size, memory, sizeof memory, board_api_table, BOARD_API_COUNT, &hooks) == MUI_SC_OK);
    CHECK(mui_sc_call(&vm, "main", "v", NULL, NULL) == MUI_SC_OK);
    CHECK(mui_sc_enter(&vm, 1) == MUI_SC_OK);
    CHECK(mui_sc_call(&vm, "main", "v", NULL, NULL) == MUI_SC_OK);      /* the root's, then the screen's */
    mui_sc_value_t args[2] = { { 3 }, { 'z' } };
    CHECK(mui_sc_call(&vm, "bump", "vic", args, NULL) == MUI_SC_OK);
    mui_sc_value_t self;
    CHECK(mui_sc_element(&vm, "go", &self));
    CHECK(mui_sc_call(&vm, "on_go", "ve", &self, NULL) == MUI_SC_OK);
    static const mui_sc_status_t traps[] = { MUI_SC_E_INDEX, MUI_SC_E_DIVIDE, MUI_SC_E_STACK };
    for (int why = 1; why <= 3; why++) {
        mui_sc_value_t w = { why };
        CHECK(mui_sc_call(&vm, "stop", "vi", &w, NULL) == traps[why - 1]);
    }
    CHECK(mui_sc_enter(&vm, 1) == MUI_SC_OK);
    CHECK(mui_sc_call(&vm, "bump", "vic", args, NULL) == MUI_SC_OK);    /* the screen's variables started again */
    CHECK(mui_sc_call(&vm, "sys_calls", "v", NULL, NULL) == MUI_SC_OK);
    CHECK(mui_sc_call(&vm, "structs", "v", NULL, NULL) == MUI_SC_OK);
    CHECK(mui_sc_call(&vm, "assets", "v", NULL, NULL) == MUI_SC_OK);
    mui_sc_value_t del;
    CHECK(mui_sc_element(&vm, "#3.del", &del));
    CHECK(mui_sc_call(&vm, "row_del", "ve", &del, NULL) == MUI_SC_OK);
    board_Cell_t cell = { "raw", { 0, 0 }, 9 };
    static const int32_t nums[] = { 10, 20 };
    CHECK(mui_sc_signature(&vm, "got") != NULL);
    snprintf(got_signature, sizeof got_signature, "%s", mui_sc_signature(&vm, "got"));
    CHECK(board_raise_got(&vm, &cell, nums, 2, 3));
    CHECK(board_raise_got(&vm, NULL, nums, 2, 4));
    /* the first run writes, the second has nothing new for the number, and a new value writes again */
    CHECK(mui_sc_bindings(&vm) == MUI_SC_OK && level == 6 && !strcmp(status, "bound"));
    level = 0;
    CHECK(mui_sc_bindings(&vm) == MUI_SC_OK && level == 0);
    CHECK(mui_sc_call(&vm, "rebind", "v", NULL, NULL) == MUI_SC_OK);
    CHECK(mui_sc_bindings(&vm) == MUI_SC_OK && level == 9);
    memcpy(from_vm, logged, sizeof logged);
    uint32_t vm_saved = saved[0];
    int vm_saves = saves;

    logged[0] = status[0] = part_text[0] = 0;
    level = hidden = saves = 0;
    saved[0] = 0;
    CHECK(muis_init());
    CHECK(muis_call("main", "v", NULL));
    CHECK(muis_enter(1));
    CHECK(muis_call("main", "v", NULL));
    int32_t plain[2] = { 3, 'z' };
    CHECK(muis_call("bump", "vic", plain));
    int32_t go = muis_element("go");
    CHECK(go >= 0 && muis_element("an_id_that_is_much_too_long_to_keep") < 0);
    CHECK(muis_call("on_go", "ve", &go));
    static const muis_trap_t c_traps[] = { MUIS_E_INDEX, MUIS_E_DIVIDE, MUIS_E_STACK };
    for (int32_t why = 1; why <= 3; why++)
        CHECK(!muis_call("stop", "vi", &why) && muis_fault == c_traps[why - 1] && muis_fault_line);
    CHECK(muis_enter(1));
    CHECK(muis_call("bump", "vic", plain));
    CHECK(muis_call("sys_calls", "v", NULL));
    CHECK(muis_call("structs", "v", NULL));
    CHECK(muis_call("assets", "v", NULL));
    int32_t del_c = muis_element("#3.del");
    CHECK(muis_call("row_del", "ve", &del_c));
    const int32_t k3 = 3, k4 = 4;
    muis_data_t data[2] = { { &cell, 1 }, { nums, 2 } };
    CHECK(muis_event("got", got_signature, &k3, data));
    data[0].data = NULL;
    CHECK(muis_event("got", got_signature, &k4, data));
    CHECK(muis_bind() && level == 6 && !strcmp(status, "bound"));
    level = 0;
    CHECK(muis_bind() && level == 0);
    CHECK(muis_call("rebind", "v", NULL) && muis_bind() && level == 9);
    CHECK(!muis_call("bump", "vi", plain) && !muis_call("absent", "v", NULL));

    CHECK(!strcmp(from_vm, logged));
    CHECK(strstr(logged, ";opened;") && strstr(logged, ";closed;opened;") && strstr(logged, " 4 50 5 status y;"));
    if (strcmp(from_vm, logged)) printf("VM: %s\nC:  %s\n", from_vm, logged);
    CHECK(strstr(logged, "144;") && strstr(logged, "note done;"));     /* it did run */
    CHECK(strstr(logged, ";n=-7 005 -2147483648|-12.346 -12.35 3 2|okz 100%;ab123;0;"));
    CHECK(strstr(logged, ";ab;5;1.5;50;1;set status;"));
    CHECK(strstr(logged, ";raw;9;2;23;cell raw;cells 3 ab;2;24;cell none;cells 3 ab;"));
    CHECK(vm_saved == 12 && saved[0] == 12 && vm_saves == 2 && saves == 2);
    mui_sc_result_free(&r);
    mui_sc_elements_free(&elements);
    printf(failures ? "sc_export: %d failures\n" : "sc_export: all passed\n", failures);
    return failures != 0;
}
