/* SPDX-License-Identifier: Apache-2.0 */
/* The table in mui_rt_lang.c describes `muis` for editors. Every word in it must
 * be one that the compiler reads, so the two can't drift apart. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mui/mui_rt_lang.h>

static int failures;

static void known(const char *source, const char *name)
{
    char quoted[40];
    snprintf(quoted, sizeof quoted, "\"%s\"", name);
    if (strstr(source, quoted)) return;
    printf("FAIL: the compiler doesn't know `%s`\n", name);
    failures++;
}

int main(void)
{
    static char source[400000];
    FILE *f = fopen(MUI_ROOT "/rt/sc/mui_sc_compile.c", "rb");
    if (!f) return 1;
    source[fread(source, 1, sizeof source - 1, f)] = 0;
    fclose(f);
    for (size_t i = 0; i < mui_rt_lang_keyword_count(); i++) known(source, mui_rt_lang_keyword(i)->name);
    for (size_t i = 0; i < mui_rt_lang_function_count(); i++) known(source, mui_rt_lang_function(i)->name);
    for (size_t i = 0; i < mui_rt_lang_method_count(); i++) known(source, mui_rt_lang_method(i)->name);
    printf(failures ? "rt_lang: %d failures\n" : "rt_lang: all passed\n", failures);
    return failures != 0;
}
