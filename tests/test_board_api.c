/* Builds and uses the C that `mg_board_api` makes from `board.mgs`. */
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
        "void key_pressed(int code, char symbol, bool held) { print(code); print((int)symbol); print(held); }\n";
    mg_sc_source_t unit = { "script", script, sizeof script - 1, 1, 0, NULL };
    mg_sc_source_t board = { "board", NULL, 0, 1, 0, NULL };
    static char text[4096];
    FILE *f = fopen(BOARD_FILE, "rb");
    CHECK(f != NULL);
    if (!f) return 1;
    board.text = text;
    board.len = fread(text, 1, sizeof text, f);
    fclose(f);

    mg_sc_input_t in = { 0 };
    in.units = &unit;
    in.unit_count = 1;
    in.board = &board;
    mg_sc_result_t r;
    CHECK(mg_sc_compile(&in, &r));
    mg_sc_hooks_t hooks = { 0 };
    hooks.print = print;
    static uint32_t memory[256];
    mg_sc_vm_t vm;
    CHECK(mg_sc_init(&vm, r.image, r.size, memory, sizeof memory, board_api_table, BOARD_API_COUNT, &hooks) == MG_SC_OK);
    CHECK(board_raise_temperature_changed(&vm, 21.0f));
    CHECK(logged == 205 && resets == 1 && !strcmp(printed, "A1 42 "));
    printed[0] = 0;
    CHECK(board_raise_key_pressed(&vm, 7, 'A', true) && !strcmp(printed, "7 65 1 "));
    CHECK(!board_raise_tick(&vm));          /* no script has it */
    mg_sc_result_free(&r);

    /* what a board file can't hold */
    static const char *const wrong[] = {
        "event void frame(const char data[]);", "void f(void) {}", "board void f(button *b);", "board int x;",
    };
    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
        mg_sc_source_t bad = { "board", wrong[i], strlen(wrong[i]), 1, 0, NULL };
        mg_sc_board_api_t api;
        CHECK(!mg_sc_board_api(&bad, &api) && api.result.error_count && !api.header);
        mg_sc_board_api_free(&api);
    }
    printf(failures ? "board_api: %d failures\n" : "board_api: all passed\n", failures);
    return failures != 0;
}
