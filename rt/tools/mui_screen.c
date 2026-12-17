/* Compiles the XML of a screen on the host, for `mui_rt_load_screen()`.
 *
 *     mui_screen <screen.xml> <screen.bin>
 *     mui_screen <screen.xml> <screen.h> <name>
 *
 * With a name, the output is a C array `name` and its size `name_size`. */
#include <stdio.h>
#include <stdlib.h>

#include "mui/mui_bundle.h"

static char *read_all(const char *path, size_t *len)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    char *data = NULL;
    size_t cap = 0;
    *len = 0;
    for (;;) {
        if (*len == cap) {
            cap = cap ? cap * 2 : 4096;
            char *grown = (char *)realloc(data, cap);
            if (!grown) break;
            data = grown;
        }
        size_t n = fread(data + *len, 1, cap - *len, f);
        *len += n;
        if (!n) {
            if (ferror(f)) break;
            fclose(f);
            return data;
        }
    }
    fclose(f);
    free(data);
    return NULL;
}

static bool write_out(const char *path, const uint8_t *data, uint32_t size, const char *name)
{
    FILE *f = fopen(path, name ? "w" : "wb");
    if (!f) return false;
    if (name) {
        fprintf(f, "/* A compiled screen, made by mui_screen. Don't edit it. */\n#include <stdint.h>\n\n"
                   "static const uint8_t %s[] = {", name);
        for (uint32_t i = 0; i < size; i++) fprintf(f, "%s%u,", i % 20 ? " " : "\n    ", (unsigned)data[i]);
        fprintf(f, "\n};\nstatic const uint32_t %s_size = %u;\n", name, (unsigned)size);
    } else {
        fwrite(data, 1, size, f);
    }
    bool ok = !ferror(f);
    return fclose(f) == 0 && ok;
}

int main(int argc, char **argv)
{
    if (argc != 3 && argc != 4) {
        fprintf(stderr, "usage: mui_screen <screen.xml> <output> [C name]\n");
        return 2;
    }
    size_t len = 0;
    char *xml = read_all(argv[1], &len);
    if (!xml) {
        fprintf(stderr, "%s: can't read it\n", argv[1]);
        return 1;
    }
    uint8_t *screen = NULL;
    uint32_t size = 0;
    char error[96];
    bool ok = mui_bundle_compile_screen(xml, len, &screen, &size, error);
    free(xml);
    if (!ok) {
        fprintf(stderr, "%s: %s\n", argv[1], error);
        return 1;
    }
    ok = write_out(argv[2], screen, size, argc == 4 ? argv[3] : NULL);
    free(screen);
    if (!ok) fprintf(stderr, "%s: can't write it\n", argv[2]);
    return !ok;
}
