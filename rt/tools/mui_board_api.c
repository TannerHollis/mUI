/* SPDX-License-Identifier: Apache-2.0 */
/* `mui_board_api board.muis outdir` writes `board_api.h` and `board_api.c`. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mui/mui_sc.h"

static bool write_text(const char *dir, const char *name, const char *text)
{
    char path[1024];
    if (snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path) return false;
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    bool ok = fwrite(text, 1, strlen(text), f) == strlen(text);
    return !fclose(f) && ok;
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: mui_board_api board.muis outdir\n");
        return 2;
    }
    static char text[65536];
    FILE *f = fopen(argv[1], "rb");
    size_t len = f ? fread(text, 1, sizeof text, f) : 0;
    if (!f || len == sizeof text || ferror(f)) {
        fprintf(stderr, "%s: can't read it, or it is 64 KB or more\n", argv[1]);
        return 1;
    }
    fclose(f);

    mui_sc_source_t board = { argv[1], text, len, 1, 0, NULL };
    mui_sc_board_api_t api;
    int status = 0;
    if (!mui_sc_board_api(&board, &api)) {
        for (size_t i = 0; i < api.result.diag_count; i++)
            fprintf(stderr, "%s:%d:%d: %s\n", argv[1], api.result.diags[i].line, api.result.diags[i].column,
                    api.result.diags[i].message);
        status = 1;
    } else if (!write_text(argv[2], "board_api.h", api.header) || !write_text(argv[2], "board_api.c", api.source)) {
        fprintf(stderr, "%s: can't write\n", argv[2]);
        status = 1;
    }
    mui_sc_board_api_free(&api);
    return status;
}
