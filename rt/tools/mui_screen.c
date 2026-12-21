/* SPDX-License-Identifier: Apache-2.0 */
/* Compiles a screen on the host, for `mui_rt_load_screen()`.
 *
 *     mui_screen [options] <name.screen> <screen.bin>
 *     mui_screen [options] <name.screen> <screen.h> <name>
 *
 *     mui_screen --conf <mui_conf.h> <file>...
 *
 * With a name, the output is a C array `name` and its size `name_size`.
 *
 * The options describe the firmware that the screen is for, and the compiler
 * refuses what that firmware would refuse, with the line:
 *
 *     --preset NAME        the switches that a preset turns off: Minimal, Standard, or Full
 *     --off "A B"          more switches that the firmware turns off
 *     --limit MACRO=N      a limit that differs from its default; repeat it for more
 *
 * `--conf` writes the configuration header of a firmware that has what the files use.
 * A file is a screen in markup, a compiled screen, a script image, or a bundle. It also
 * prints the memory that the scripts and the images of a bundle need. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mui/mui_bundle.h"
#include "mui/mui_rt_target.h"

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
        fprintf(f, "/* SPDX-License-Identifier: Apache-2.0 */\n"
                   "/* A compiled screen, made by mui_screen. Don't edit it. */\n#include <stdint.h>\n\n"
                   "static const uint8_t %s[] = {", name);
        for (uint32_t i = 0; i < size; i++) fprintf(f, "%s%u,", i % 20 ? " " : "\n    ", (unsigned)data[i]);
        fprintf(f, "\n};\nstatic const uint32_t %s_size = %u;\n", name, (unsigned)size);
    } else {
        fwrite(data, 1, size, f);
    }
    bool ok = !ferror(f);
    return fclose(f) == 0 && ok;
}

#define LIMITS_MAX 16

/* Whether a file can be written over: it isn't there, or this tool made it */
static bool ours(const char *path)
{
    const char *head = MUI_BUNDLE_CONF_HEAD;
    size_t len;
    char *text = read_all(path, &len);
    if (!text) return true;
    size_t at = 0;
    for (; at < len && *head; at++) {
        if (text[at] == '\r') continue;
        if (text[at] != *head) break;
        head++;
    }
    free(text);
    return !*head || !len;
}

static int conf(int argc, char **argv)
{
    mui_bundle_uses_t uses;
    char error[96];
    memset(&uses, 0, sizeof uses);
    if (argc < 4) {
        fprintf(stderr, "usage: mui_screen --conf <mui_conf.h> <file>...\n");
        return 2;
    }
    if (!ours(argv[2])) {
        fprintf(stderr, "%s: this tool didn't make it, so it stays as it is: give another name\n", argv[2]);
        return 1;
    }
    for (int i = 3; i < argc; i++) {
        size_t len = 0;
        char *data = read_all(argv[i], &len);
        if (!data) {
            fprintf(stderr, "%s: can't read it\n", argv[i]);
            return 1;
        }
        bool ok = true;
        if (len < 4 || (memcmp(data, "MUV2", 4) && memcmp(data, "MUSC", 4) && memcmp(data, "MUB1", 4))) {    /* markup */
            uint8_t *screen = NULL;
            uint32_t size = 0;
            ok = mui_bundle_compile_screen(data, len, &screen, &size, error) && mui_bundle_uses(&uses, screen, size, 0, error);
            free(screen);
        } else ok = mui_bundle_uses(&uses, data, (uint32_t)len, 0, error);
        free(data);
        if (!ok) {
            fprintf(stderr, "%s: %s\n", argv[i], error);
            return 1;
        }
    }
    char *text = mui_bundle_conf(&uses);
    FILE *f = text ? fopen(argv[2], "w") : NULL;
    bool ok = f && fputs(text, f) >= 0;
    if (f) ok = fclose(f) == 0 && ok;
    free(text);
    if (!ok) {
        fprintf(stderr, "%s: can't write it\n", argv[2]);
        return 1;
    }
    printf("%s: %u screens, %u scripts\n", argv[2], (unsigned)uses.screens, (unsigned)uses.scripts);
    if (uses.scripts) printf("scripts need %u bytes: mui_rt_app_t.script\n", (unsigned)uses.script_memory);
    if (uses.image_memory) printf("images need %u bytes at their own size: mui_config_t.memory.images\n", (unsigned)uses.image_memory);
    if (!uses.scripts && (uses.needs & MUI_RT_NEED_SCRIPTS))
        printf("the screens have scripts: add the bundle or the script image, for a shorter list and the memory that they need\n");
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "--conf")) return conf(argc, argv);
    static char off[2048];
    mui_bundle_limit_t limits[LIMITS_MAX];
    mui_bundle_profile_t profile = { off, limits, 0 };
    bool profiled = false;
    int i = 1;
    for (; i + 1 < argc && !strncmp(argv[i], "--", 2); i += 2) {
        const char *v = argv[i + 1];
        profiled = true;
        if (!strcmp(argv[i], "--preset")) {
            unsigned n, k = 0;
            const mui_rt_target_preset_t *p = mui_rt_target_presets(&n);
            while (k < n && strcmp(p[k].name, v)) k++;
            if (k == n) {
                fprintf(stderr, "no such preset: %s\n", v);
                return 2;
            }
            v = p[k].off;
        } else if (!strcmp(argv[i], "--limit")) {
            const char *eq = strchr(v, '=');
            if (!eq || profile.limit_count == LIMITS_MAX) {
                fprintf(stderr, "--limit takes MACRO=N\n");
                return 2;
            }
            argv[i + 1][eq - v] = 0;
            limits[profile.limit_count].macro = v;
            limits[profile.limit_count++].value = atoi(eq + 1);
            continue;
        } else if (strcmp(argv[i], "--off")) {
            fprintf(stderr, "unknown option: %s\n", argv[i]);
            return 2;
        }
        if (strlen(off) + strlen(v) + 2 > sizeof off) {
            fprintf(stderr, "too many switches\n");
            return 2;
        }
        if (off[0]) strcat(off, " ");
        strcat(off, v);
    }
    argc -= i - 1;
    argv += i - 1;
    if (argc != 3 && argc != 4) {
        fprintf(stderr, "usage: mui_screen [--preset NAME] [--off \"A B\"] [--limit MACRO=N] <name.screen> <output> [C name]\n"
                        "       mui_screen --conf <mui_conf.h> <file>...\n");
        return 2;
    }
    char error[96];
    if (profiled && !mui_bundle_set_profile(&profile, error)) {
        fprintf(stderr, "%s\n", error);
        return 2;
    }
    size_t len = 0;
    char *text = read_all(argv[1], &len);
    if (!text) {
        fprintf(stderr, "%s: can't read it\n", argv[1]);
        return 1;
    }
    uint8_t *screen = NULL;
    uint32_t size = 0;
    bool ok = mui_bundle_compile_screen(text, len, &screen, &size, error);
    free(text);
    if (!ok) {
        fprintf(stderr, "%s: %s\n", argv[1], error);
        return 1;
    }
    ok = write_out(argv[2], screen, size, argc == 4 ? argv[3] : NULL);
    free(screen);
    if (!ok) fprintf(stderr, "%s: can't write it\n", argv[2]);
    return !ok;
}
