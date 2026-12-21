/* SPDX-License-Identifier: Apache-2.0 */
/* Data assets: the bundle section, the lookup, and the script calls */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mui/mui_rt_assets.h"
#include "mui/mui_sc.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

static char printed[1024];
static void print(const char *text, void *user)
{
    (void)user;
    strncat(printed, text, sizeof printed - strlen(printed) - 2);
    strcat(printed, ";");
}
static int32_t find(const char *name, void *user) { (void)user; return mui_rt_asset(name); }
static int32_t size_of_asset(int32_t h, void *user)
{
    mui_asset_t a;
    uint32_t size;
    (void)user;
    return mui_rt_asset_at(h, &a, &size) ? (int32_t)size : -1;
}
static bool read_asset(int32_t h, uint32_t offset, void *data, uint32_t len, void *user)
{
    mui_asset_t a;
    uint32_t size;
    (void)user;
    if (!mui_rt_asset_at(h, &a, &size)) return false;
    CHECK(offset <= size && len <= size - offset);      /* the VM keeps a read inside the asset */
    mui_asset_read(&a, offset, data, len);
    return true;
}

/* 0..3: two int16, 4..7: an int32, 8..: a text */
static const uint8_t data[] = { 0x34, 0x12, 0xFE, 0xFF, 0x78, 0x56, 0x34, 0x12, 'h', 'e', 'l', 'l', 'o' };

static const char script[] =
    "struct rec { int a; char c; bool b; };\n"
    "void run() {\n"
    "    int h = asset(\"cal\");\n"
    "    print(h > 0);\n"
    "    print(asset_size(h));\n"
    "    print(asset_size(0));\n"
    "    print(asset_u16(h, 0));\n"
    "    print(asset_i16(h, 2));\n"
    "    print(asset_u16(h, 2));\n"
    "    print(asset_i32(h, 4));\n"
    "    print(asset_u8(h, 3));\n"
    "    print(asset_i8(h, 3));\n"
    "    print(asset_i32(h, 10));\n"           /* past the end */
    "    print(asset_u8(h, -1));\n"
    "    int n;\n"
    "    print(asset_read(h, 4, n));\n"
    "    print(n);\n"
    "    int v[4];\n"
    "    v[2] = 7;\n"
    "    print(asset_read(h, 4, v));\n"        /* two whole ints fit */
    "    print(v[0]);\n"
    "    print(v[2]);\n"
    "    char text[4];\n"
    "    print(asset_text(h, 8, text));\n"
    "    print(text);\n"
    "    char all[16];\n"
    "    print(asset_text(h, 8, all));\n"
    "    print(all);\n"
    "    print(asset_text(h, 99, all));\n"
    "    print(strlen(all));\n"
    "    struct rec r[2];\n"
    "    print(asset_read(h, 4, r));\n"
    "    print(r[0].a);\n"
    "    struct rec one;\n"
    "    print(asset_read(h, 8, one));\n"      /* too short for one */
    "    print(asset_read(0, 0, v));\n"
    "    print(asset(\"none\"));\n"
    "}\n";

static const char expected[] = "1;13;-1;4660;-2;65534;305419896;255;-1;0;0;1;305419896;2;305419896;7;3;hel;5;hello;0;0;1;305419896;0;0;0;";

int main(void)
{
    const mui_bundle_item_t items[] = { { .name = "cal", .kind = MUI_BUNDLE_DATA, .section = MUI_SECTION_DATA,
                                          .data = data, .size = sizeof data } };
    const uint32_t align[MUI_BUNDLE_SECTIONS] = { 0 };
    mui_bundle_image_t image;
    mui_bundle_t bundle;
    CHECK(mui_bundle_write(items, 1, align, &image));
    const mui_asset_t file = MUI_ASSET_MEM(image.file);
    CHECK(mui_bundle_open(&bundle, &file));
    mui_rt_assets_bundle(&bundle);

    mui_asset_t a;
    uint32_t size = 0;
    const int32_t h = mui_rt_asset("cal");
    CHECK(h > 0 && mui_rt_asset("none") == 0);
    CHECK(mui_rt_asset_at(h, &a, &size) && size == sizeof data && !memcmp(a.mem, data, sizeof data));
    CHECK(!mui_rt_asset_at(0, &a, &size) && !mui_rt_asset_at(99, &a, &size) && !mui_rt_asset_at(-1, &a, &size));
    CHECK(mui_rt_asset_verify(h));
    image.file[image.section_offset[MUI_SECTION_DATA] + 2] ^= 1;
    CHECK(!mui_rt_asset_verify(h));
    image.file[image.section_offset[MUI_SECTION_DATA] + 2] ^= 1;

    /* a list wins over the bundle, and works without one */
    static uint8_t listed[sizeof data + 4];
    memcpy(listed, data, sizeof data);
    const uint32_t crc = mui_bundle_data_crc(data, sizeof data);
    for (int i = 0; i < 4; i++) listed[sizeof data + i] = (uint8_t)(crc >> (8 * i));
    static mui_rt_asset_entry_t list[1];
    list[0] = (mui_rt_asset_entry_t){ "cal", MUI_ASSET_MEM(listed), sizeof data };
    mui_rt_assets_list(list, 1);
    CHECK(mui_rt_asset("cal") != h && mui_rt_asset_verify(mui_rt_asset("cal")));
    mui_rt_assets_list(NULL, 0);
    CHECK(mui_rt_asset("cal") == h);

    /* the script calls, in the VM */
    const char *const names[] = { "cal", "none" };
    const mui_sc_source_t unit = { .name = "main", .text = script, .len = sizeof script - 1 };
    mui_sc_input_t in = { .units = &unit, .unit_count = 1, .assets = names, .asset_count = 2 };
    mui_sc_result_t r;
    CHECK(mui_sc_compile(&in, &r));
    for (size_t i = 0; i < r.diag_count; i++) printf("%d: %s\n", r.diags[i].line, r.diags[i].message);
    static uint32_t memory[512];
    mui_sc_hooks_t hooks = { .print = print, .asset_find = find, .asset_size = size_of_asset, .asset_read = read_asset };
    static mui_sc_vm_t vm;
    CHECK(mui_sc_init(&vm, r.image, r.size, memory, sizeof memory, NULL, 0, &hooks) == MUI_SC_OK);
    CHECK(mui_sc_call(&vm, "run", "v", NULL, NULL) == MUI_SC_OK);
    CHECK(!strcmp(printed, expected));
    if (strcmp(printed, expected)) printf("got %s\n", printed);
    mui_sc_result_free(&r);

    /* without the hooks a script finds nothing, and doesn't trap */
    CHECK(mui_sc_compile(&in, &r));
    memset(&hooks, 0, sizeof hooks);
    hooks.print = print;
    printed[0] = 0;
    CHECK(mui_sc_init(&vm, r.image, r.size, memory, sizeof memory, NULL, 0, &hooks) == MUI_SC_OK);
    CHECK(mui_sc_call(&vm, "run", "v", NULL, NULL) == MUI_SC_OK);
    CHECK(!strncmp(printed, "0;-1;-1;0;", 10));
    mui_sc_result_free(&r);

    /* wrong uses fail to compile */
    static const char *const wrong[] = {
        "void f() { int h = asset(\"nope\"); }\n",
        "void f(const char n[]) { int h = asset(n); }\n",
        "void f() { const int v[2]; asset_read(1, 0, v); }\n",
        "void f() { asset_read(1, 0, 5); }\n",
        "void f() { int v[2]; asset_text(1, 0, v); }\n",
    };
    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
        const mui_sc_source_t bad = { .name = "main", .text = wrong[i], .len = strlen(wrong[i]) };
        in.units = &bad;
        CHECK(!mui_sc_compile(&in, &r));
        mui_sc_result_free(&r);
    }
    mui_bundle_free(&image);
    if (failures) return 1;
    puts("rt_assets: all passed");
    return 0;
}
