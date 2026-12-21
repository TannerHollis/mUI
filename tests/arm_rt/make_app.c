/* SPDX-License-Identifier: Apache-2.0 */
/* Makes the bundle of the size firmware as C, and checks that `app.h` is up to date:
 *
 *   test_arm_app app.h             fails if the file differs
 *   test_arm_app app.h --write     writes it
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_bundle.h>
#include <mui/mui_sc.h>

#define SCRIPT "void f(button *self) { t->text = \"x\"; }"
static const char screen[] = "<mui><label id=\"t\">Hi</label><button onclick=\"f\">B</button>"
                             "<script type=\"muis\">" SCRIPT "</script></mui>";

int main(int argc, char **argv)
{
    static const mui_sc_element_t elements[] = { { "t", "label", 1 } };
    static char text[16384], old[sizeof text];
    mui_sc_source_t units[2] = { { 0 }, { 0 } };
    mui_sc_input_t in = { 0 };
    mui_sc_result_t r;
    mui_bundle_image_t b;
    uint8_t *compiled;
    const uint8_t *main_part, *home_part;
    uint32_t size, main_size, home_size;
    char why[96];
    if (argc < 2) return 2;
    units[0].text = "";
    units[1].text = SCRIPT;
    units[1].len = strlen(SCRIPT);
    units[1].screen = 1;
    units[1].screen_name = "home";
    in.units = units;
    in.unit_count = 2;
    in.elements = elements;
    in.element_count = 1;
    if (!mui_sc_compile(&in, &r) || !mui_bundle_compile_screen(screen, sizeof screen - 1, &compiled, &size, why)) return 1;
    if (!mui_sc_part(r.image, r.size, 0, &main_part, &main_size) || !mui_sc_part(r.image, r.size, 1, &home_part, &home_size)) return 1;
    const mui_bundle_item_t items[] = {
        { "home", MUI_BUNDLE_SCREEN, MUI_SECTION_SCREENS, compiled, size, 1 },
        { "main", MUI_BUNDLE_SCRIPT, MUI_SECTION_SCRIPTS, main_part, main_size, 0 },
        { "@1", MUI_BUNDLE_SCRIPT, MUI_SECTION_SCRIPTS, home_part, home_size, 0 },
    };
    if (!mui_bundle_write(items, 3, NULL, &b)) return 1;

    size_t n = (size_t)snprintf(text, sizeof text,
        "/* SPDX-License-Identifier: Apache-2.0 */\n"
        "/* Made by make_app.c, which `ctest -R arm_app` runs. The bundle has one screen and its\n"
        " * script:\n *\n"
        " *   <mui><label id=\"t\">Hi</label><button onclick=\"f\">B</button>\n"
        " *   <script type=\"muis\">%s</script></mui> */\n"
        "#include <stdint.h>\n\n#define APP_SCREEN_AT %u\n#define APP_SCREEN_SIZE %u\n"
        "static const uint8_t app[] __attribute__((aligned(4))) = {",
        SCRIPT, (unsigned)b.section_offset[MUI_SECTION_SCREENS], (unsigned)size);
    for (uint32_t i = 0; i < b.file_size; i++)
        n += (size_t)snprintf(text + n, sizeof text - n, "%s%u,", i % 16 ? " " : "\n    ", (unsigned)b.file[i]);
    n += (size_t)snprintf(text + n, sizeof text - n, "\n};\n");
    mui_bundle_free(&b);
    mui_sc_result_free(&r);
    free(compiled);

    if (argc > 2) {
        FILE *f = fopen(argv[1], "wb");
        if (!f) return 1;
        fwrite(text, 1, n, f);
        fclose(f);
        return 0;
    }
    FILE *f = fopen(argv[1], "rb");
    size_t have = 0;
    for (int c; f && (c = fgetc(f)) != EOF;)
        if (c != '\r' && have < sizeof old) old[have++] = (char)c;
    if (f) fclose(f);
    if (have == n && !memcmp(old, text, n)) return 0;
    printf("app.h is out of date: run test_arm_app with its path and --write\n");
    return 1;
}
