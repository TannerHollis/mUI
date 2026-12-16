/* A bundle: the screens of a project, their scripts, and other assets, found by
 * name, in memory or in external storage, with no filesystem.
 * `docs/SCREEN_BUNDLE_DESIGN.md` has the format. */
#ifndef MG_BUNDLE_H
#define MG_BUNDLE_H

#include "mgui/mg_rt.h"

#ifdef __cplusplus
extern "C" {
#endif

/* What an entry is. One name can have an entry of each kind, as a screen and
 * its script do. */
enum {
    MG_BUNDLE_XML = 1,      /* A screen as XML text, plain or packed. */
    MG_BUNDLE_SCREEN,       /* A compiled screen. */
    MG_BUNDLE_SCRIPT,       /* The bytecode of a script. */
    MG_BUNDLE_FONT,
    MG_BUNDLE_IMAGE,
    MG_BUNDLE_DATA
};

/* The blocks that you can place in memory on their own. */
enum { MG_SECTION_SCREENS, MG_SECTION_SCRIPTS, MG_SECTION_FONTS, MG_SECTION_IMAGES, MG_BUNDLE_SECTIONS };

/* A bundle is one file by default: the header, the table, and then the sections.
 * `mg_bundle_open()` fills this from the file. For a bundle that you split into
 * one file for each section, you write it yourself, as the generated code does. */
typedef struct {
    mg_asset_t table;                           /* The header and the table. */
    mg_asset_t section[MG_BUNDLE_SECTIONS];     /* Where each block is. Leave an empty one 0. */
} mg_bundle_t;

/* The hash of a name, which is all that the table keeps of it. */
uint32_t mg_bundle_hash(const char *name);

/* Opens a bundle in one file: `file` is where it starts, in memory
 * (`MG_ASSET_MEM`) or in external storage (`MG_ASSET_EXT`), which you read
 * through the driver of `mg_storage_init()`. Returns false if it isn't a whole
 * bundle that holds its sections. It reads from storage, so call it from the
 * main loop. */
bool mg_bundle_open(mg_bundle_t *bundle, const mg_asset_t *file);

/* Checks the header and the CRC of the table. It reads the whole table, so call
 * it once, from the main loop. */
bool mg_bundle_check(const mg_bundle_t *bundle);

/* Finds the entry of a name and a kind. Returns false if there is none. It reads
 * from storage, so call it from the main loop. */
bool mg_bundle_find(const mg_bundle_t *bundle, const char *name, uint8_t kind, mg_asset_t *out, uint32_t *size);

/* The number that the scripts know a screen by, from its XML entry, or 0 if the
 * screen has none. It reads from storage, so call it from the main loop. */
uint8_t mg_bundle_screen(const mg_bundle_t *bundle, const char *name);

#if MG_RT_PAGES
/* Makes `mg_rt_navigate()` load screens from the bundle. A name that isn't in
 * it still goes to the function of `mg_rt_set_pages()`. `bundle` must stay
 * valid. NULL removes it. Returns false if `mg_bundle_check()` fails. Call it
 * from the main loop. */
bool mg_rt_set_bundle(const mg_bundle_t *bundle);
#endif

/* ------------------------------------------------------------- on the host */

/* The writer is in `rt/tools/mg_bundle_write.c`, for the tools that build a
 * bundle. It uses `malloc()`. */
typedef struct {
    const char *name;
    uint8_t kind, section;
    const void *data;
    uint32_t size;
    /* For a screen: the number that its scripts had when they compiled, as in
     * `mg_sc_source_t`. 0 for a screen with no script, and for other entries. */
    uint8_t screen;
} mg_bundle_item_t;

typedef struct {
    uint8_t *file;                              /* The whole bundle in one file: the default output. */
    uint32_t file_size;
    uint8_t *table;                             /* For a split bundle: the header and the table. */
    uint32_t table_size;
    uint8_t *section[MG_BUNDLE_SECTIONS];       /* NULL if the section is empty. */
    uint32_t section_size[MG_BUNDLE_SECTIONS];
    uint32_t section_offset[MG_BUNDLE_SECTIONS];    /* In `file`. 0 for an empty section. */
    char error[96];
} mg_bundle_image_t;

/* Compiles the XML of a screen into the form that `mg_rt_load_screen()` reads,
 * for a `MG_BUNDLE_SCREEN` item. The writer is in `rt/tools/mg_screen_write.c`,
 * with `rt/src/mg_xml.c`. Returns false, with `error`, if the XML is wrong or
 * memory runs out. Free `*out` with `free()`. */
bool mg_bundle_compile_screen(const char *xml, size_t len, uint8_t **out, uint32_t *size, char error[96]);

/* Lays out the items. Each one starts on a multiple of 4 bytes in its section,
 * and each section in `file` on a multiple of its value in `align`, which is a
 * power of 2 of at least 4. `align` or a value in it can be 0, which means 4.
 * Returns false, with `out->error`, for two names with one hash and kind, a bad
 * section, or too little memory. Free `out` with `mg_bundle_free()` in both
 * cases. */
bool mg_bundle_write(const mg_bundle_item_t *items, size_t count, const uint32_t align[MG_BUNDLE_SECTIONS],
                     mg_bundle_image_t *out);
void mg_bundle_free(mg_bundle_image_t *out);

#ifdef __cplusplus
}
#endif
#endif
