/* SPDX-License-Identifier: Apache-2.0 */
/* Builds and uses the C that `mui_board_api` makes from `board.muis`. */
#include <stdio.h>
#include <string.h>

#include "board_api.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static int32_t logged;
static int resets;
static char printed[64];

int32_t board_adc_read(int32_t channel) { return channel * 100; }
void board_store_log(const int32_t *rows, size_t rows_len) { for (size_t i = 0; i < rows_len; i++) logged += rows[i]; }
void board_serial_number(char *out, size_t out_len) { if (out_len >= 3) memcpy(out, "A1", 3); }
float board_scale(float value, bool twice, char unit) { return unit == 'x' && twice ? value * 2 : value; }
void board_reset(void) { resets++; }
int32_t board_total(const board_Reading_t *rows, size_t rows_len)
{
    int32_t sum = 0;
    for (size_t i = 0; i < rows_len; i++) sum += rows[i].at.x + rows[i].at.y + (int32_t)rows[i].level[1];
    return sum;
}
void board_fill(board_Reading_t *out)
{
    if (!out) { resets += 100; return; }
    strcpy(out->tag, "hw");
    out->ok = true;
    out->at.x = 4;
    out->at.y = 5;
    out->level[0] = 1.5f;
    out->level[1] = 6.0f;
    out->unit = 'V';
}

static void print(const char *text, void *user)
{
    (void)user;
    if (strlen(printed) + strlen(text) + 2 < sizeof printed) { strcat(printed, text); strcat(printed, " "); }
}

int main(void)
{
    static const char script[] =
        "void temperature_changed(float c) {\n"
        "  int rows[2] = { adc_read(2), 5 }; store_log(rows);\n"
        "  char id[4]; serial_number(id); print(id);\n"
        "  print((int)scale(c, true, 'x')); reset();\n"
        "}\n"
        "void key_pressed(int code, char symbol, bool held) { print(code); print((int)symbol); print(held); }\n"
        "Reading log[3];\n"
        "void measured(const Reading *one, int count) {\n"
        "  if (one == NULL) { fill(NULL); return; }\n"
        "  print(one->tag); print(one->ok); print(one->at.y); print(one->level[1]); print(count);\n"
        "  fill(&log[1]); print(log[1].tag); print(log[1].at.x); print(log[1].unit == 'V'); print(total(log)); }\n"
        "void batch(const Reading rows[], const char note[]) { print(len(rows)); print(total(rows)); print(note); }\n";
    mui_sc_source_t unit = { "script", script, sizeof script - 1, 1, 0, NULL };
    mui_sc_source_t board = { "board", NULL, 0, 1, 0, NULL };
    static char text[4096];
    FILE *f = fopen(BOARD_FILE, "rb");
    CHECK(f != NULL);
    if (!f) return 1;
    board.text = text;
    board.len = fread(text, 1, sizeof text, f);
    fclose(f);

    mui_sc_input_t in = { 0 };
    in.units = &unit;
    in.unit_count = 1;
    in.board = &board;
    mui_sc_result_t r;
    CHECK(mui_sc_compile(&in, &r));
    mui_sc_hooks_t hooks = { 0 };
    hooks.print = print;
    static uint32_t memory[512];
    mui_sc_vm_t vm;
    CHECK(mui_sc_init(&vm, r.image, r.size, memory, sizeof memory, board_api_table, BOARD_API_COUNT, &hooks) == MUI_SC_OK);
    CHECK(board_raise_temperature_changed(&vm, 21.0f));
    CHECK(logged == 205 && resets == 1 && !strcmp(printed, "A1 42 "));
    printed[0] = 0;
    CHECK(board_raise_key_pressed(&vm, 7, 'A', true) && !strcmp(printed, "7 65 1 "));
    CHECK(!board_raise_tick(&vm));          /* no script has it */

    /* structs, both ways: what C fills, the script reads, and the reverse */
    board_Reading_t readings[2];
    memset(readings, 0, sizeof readings);
    board_fill(&readings[0]);
    board_fill(&readings[1]);
    readings[1].at.x = 100;
    printed[0] = 0;
    CHECK(board_raise_measured(&vm, &readings[0], 3));
    CHECK(!strcmp(printed, "hw 1 5 6 3 hw 4 1 15 "));
    printed[0] = 0;
    CHECK(board_raise_batch(&vm, readings, 2, "ok", 3));
    CHECK(!strcmp(printed, "2 126 ok "));
    resets = 0;
    CHECK(board_raise_measured(&vm, NULL, 0) && resets == 100);
    CHECK(!board_raise_batch(&vm, readings, 1000, "ok", 3));        /* too big for the VM's memory */

    /* a firmware built for another layout of the struct doesn't load the image */
    static const char *const other = "struct Point { int x; int y; }; struct Reading { char tag[5]; bool ok; Point at;"
                                     " float level[2]; char units; }; board void fill(Reading *out);";
    mui_sc_source_t changed = { "board", other, strlen(other), 1, 0, NULL };
    static const char use[] = "void f() { Reading r; fill(&r); }";
    mui_sc_source_t u = { "u", use, sizeof use - 1, 1, 0, NULL };
    mui_sc_input_t in2 = { 0 };
    in2.units = &u;
    in2.unit_count = 1;
    in2.board = &changed;
    mui_sc_result_t r2;
    static uint32_t memory2[256];
    mui_sc_vm_t vm2;
    CHECK(mui_sc_compile(&in2, &r2));
    CHECK(mui_sc_init(&vm2, r2.image, r2.size, memory2, sizeof memory2, board_api_table, BOARD_API_COUNT, &hooks) ==
          MUI_SC_E_BOARD);
    mui_sc_result_free(&r2);
    mui_sc_result_free(&r);

    /* what a board file can't hold */
    static const char *const wrong[] = {
        "event void frame(int *data);", "void f(void) {}", "board void f(button *b);", "board int x;",
    };
    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
        mui_sc_source_t bad = { "board", wrong[i], strlen(wrong[i]), 1, 0, NULL };
        mui_sc_board_api_t api;
        CHECK(!mui_sc_board_api(&bad, &api) && api.result.error_count && !api.header);
        mui_sc_board_api_free(&api);
    }
    printf(failures ? "board_api: %d failures\n" : "board_api: all passed\n", failures);
    return failures != 0;
}
