/* SPDX-License-Identifier: Apache-2.0 */
/* A bundle: the screens of a project, their scripts, and other assets, found by
 * name, in memory or in external storage, with no filesystem.
 * `docs/SCREEN_BUNDLE_DESIGN.md` has the format. */
#ifndef MUI_BUNDLE_H
#define MUI_BUNDLE_H

#include "mui/mui_rt.h"

#ifdef __cplusplus
extern "C" {
#endif

/* What an entry is. One name can have an entry of each kind, as a screen and
 * its script do. */
enum {
    MUI_BUNDLE_SCREEN = 2,  /* A compiled screen. */
    MUI_BUNDLE_SCRIPT,      /* The bytecode of a script. */
    MUI_BUNDLE_FONT,
    MUI_BUNDLE_IMAGE,
    MUI_BUNDLE_DATA,
    MUI_BUNDLE_TEMPLATE     /* A compiled screen with one element. It goes in the screens section. */
};

/* The version of the bundle's format, in its header. A bundle of another version
 * doesn't open: you build it again with the tools of this version. Version 4 holds
 * screens of format 2, the operations that `mui_bundle_compile_screen()` writes. */
#define MUI_BUNDLE_VERSION 4

/* The blocks that you can place in memory on their own. */
enum { MUI_SECTION_SCREENS, MUI_SECTION_SCRIPTS, MUI_SECTION_FONTS, MUI_SECTION_IMAGES, MUI_SECTION_DATA,
       MUI_BUNDLE_SECTIONS };

/* A bundle is one file by default: the header, the table, and then the sections.
 * `mui_bundle_open()` fills this from the file. For a bundle that you split into
 * one file for each section, you write it yourself, as the generated code does. */
typedef struct mui_bundle {
    mui_asset_t table;                          /* The header and the table. */
    mui_asset_t section[MUI_BUNDLE_SECTIONS];   /* Where each block is. Leave an empty one 0. */
} mui_bundle_t;

/* The hash of a name, which is all that the table keeps of it. */
uint32_t mui_bundle_hash(const char *name);

/* Opens a bundle in one file: `file` is where it starts, in memory
 * (`MUI_ASSET_MEM`) or in external storage (`MUI_ASSET_EXT`), which you read
 * through `mui_config_t.storage`. Returns false if it isn't a whole
 * bundle that holds its sections. It reads from storage, so call it from the
 * main loop. */
bool mui_bundle_open(mui_bundle_t *bundle, const mui_asset_t *file);

/* Checks the header and the CRC of the table. It reads the whole table, so call
 * it once, from the main loop. */
bool mui_bundle_check(const mui_bundle_t *bundle);

/* Finds the entry of a name and a kind. Returns false if there is none. It reads
 * from storage, so call it from the main loop. */
bool mui_bundle_find(const mui_bundle_t *bundle, const char *name, uint8_t kind, mui_asset_t *out, uint32_t *size);

/* The place of the entry of a name and a kind in the table, or -1 if there is
 * none. It reads from storage, so call it from the main loop. */
int32_t mui_bundle_index(const mui_bundle_t *bundle, const char *name, uint8_t kind);

/* As `mui_bundle_find()`, for the entry at a place in the table. Returns false
 * if there is no such entry, or if it has another kind. It reads from storage,
 * so call it from the main loop. */
bool mui_bundle_at(const mui_bundle_t *bundle, int32_t index, uint8_t kind, mui_asset_t *out, uint32_t *size);

/* Adds `len` bytes to a CRC-32. Start with 0xFFFFFFFF, and invert the result. */
uint32_t mui_bundle_crc(uint32_t crc, const void *data, uint32_t len);

/* The number that the scripts know a screen by, from its screen entry, or 0 if the
 * screen has none. It reads from storage, so call it from the main loop. */
uint8_t mui_bundle_screen(const mui_bundle_t *bundle, const char *name);

#if MUI_USE_PAGES
/* Makes `mui_rt_navigate()` load screens from the bundle, and `mui_rt_add()` its
 * templates. Screens find their fonts and images in it too, by name.
 * `mui_rt_begin()` calls this for you. A screen that isn't in
 * it still goes to the function of `mui_rt_set_pages()`. `bundle` must stay
 * valid. NULL removes it. Returns false if `mui_bundle_check()` fails. Call it
 * from the main loop. */
bool mui_rt_set_bundle(const mui_bundle_t *bundle);
#endif

/* ------------------------------------------------------------- on the host */

/* The writer is in `rt/tools/mui_bundle_write.c`, for the tools that build a
 * bundle. It uses `malloc()`. */
typedef struct {
    const char *name;
    uint8_t kind, section;
    const void *data;
    uint32_t size;
    /* For a screen: the number that its scripts had when they compiled, as in
     * `mui_sc_source_t`. 0 for a screen with no script, and for other entries. */
    uint8_t screen;
} mui_bundle_item_t;

typedef struct {
    uint8_t *file;                              /* The whole bundle in one file: the default output. */
    uint32_t file_size;
    uint8_t *table;                             /* For a split bundle: the header and the table. */
    uint32_t table_size;
    uint8_t *section[MUI_BUNDLE_SECTIONS];      /* NULL if the section is empty. */
    uint32_t section_size[MUI_BUNDLE_SECTIONS];
    uint32_t section_offset[MUI_BUNDLE_SECTIONS];   /* In `file`. 0 for an empty section. */
    char error[96];
} mui_bundle_image_t;

/* Compiles the text of a screen into the operations that `mui_rt_load_screen()`
 * runs, for a `MUI_BUNDLE_SCREEN` or `MUI_BUNDLE_TEMPLATE` item. It finds each
 * tag's number, reads each attribute into its type, applies the `<style>` rules
 * and the classes, and trims the text, so the device parses no text. The writer
 * is in `rt/tools/mui_screen_write.c`, with `rt/tools/mui_xml.c`. Returns false,
 * with `error` and the line, for an unknown element, a `<script>` that isn't
 * `type="muis"`, a slider or an arc whose `max` isn't above `min`, bad markup, or
 * too little memory, and for what the profile of `mui_bundle_set_profile()`
 * leaves out. Free `*out` with `free()`. */
bool mui_bundle_compile_screen(const char *text, size_t len, uint8_t **out, uint32_t *size, char error[96]);

/* A limit of the firmware that the screens are for: the macro, as in
 * `mui_rt_target_limits()`, and its value. */
typedef struct {
    const char *macro;
    int32_t value;
} mui_bundle_limit_t;

/* What the firmware that the screens are for leaves out, and its limits. The
 * compiler then refuses a screen that the firmware would refuse, at the first
 * element that needs what is missing, with its line. */
typedef struct {
    /* The switches that the firmware turns off, separated by spaces, such as
     * "MUI_USE_CHART MUI_USE_SHADOW": the `off` of a `mui_rt_target_preset_t`,
     * or your own list. The compiler adds each switch that needs one that is
     * off. NULL or "" for none. */
    const char *off;
    /* The limits that differ from their defaults. The compiler checks
     * `MUI_MAX_TABS`, `MUI_MAX_CHART_SERIES`, `MUI_MAX_GRID`,
     * `MUI_MAX_DEPTH`, `MUI_MAX_WINDOW`, and `MUI_MAX_SCRIPT_ID`, at their defaults if
     * you leave them out. It takes the other limits of the table, and ignores
     * them: a screen can't break them. */
    const mui_bundle_limit_t *limits;
    size_t limit_count;
} mui_bundle_profile_t;

/* Makes `mui_bundle_compile_screen()` check each screen against `profile`. With
 * NULL, it checks nothing, as before. Returns false, with `error`, for a name
 * that isn't a switch or a limit of the tables, or a limit below 1; the compiler
 * then checks nothing. The strings needn't stay valid. Call it from the thread
 * that compiles. The errors that a profile adds are, with the line:
 *   "line 12: <chart>: the firmware is built with `MUI_USE_CHART=0`"
 *   "line 12: <panel>: the firmware is built with `MUI_USE_SHADOW=0`"
 *   "line 12: <tabview> has 7 tabs: the firmware allows 6 (MUI_MAX_TABS)" */
bool mui_bundle_set_profile(const mui_bundle_profile_t *profile, char error[96]);

/* The `MUI_RT_SCRIPT_*` bits that the profile leaves out, to give the script
 * compiler as `mui_sc_input_t.without`, so that its scripts follow the same
 * rule. 0 without a profile. */
uint16_t mui_bundle_profile_without(void);

/* A tag of your own, for the compiler. `id` is the number that its
 * `mui_rt_tag_t` has, from 128 to 254. `args` lists the attributes that `create`
 * reads, in order, as `name:type` with spaces between them, for example
 * `"value:i caption:s"`. The types are `s` (a string), `b` (a boolean, 1 byte),
 * `u` (0 to 255, 1 byte), `i` (-32768 to 32767, 2 bytes), and `c` (a color, 4
 * bytes). An absent attribute is 0, or an empty string. With `content` true, the
 * element's text goes to the tag's `text` hook. Every tag also takes the
 * attributes that all tags have, such as `x`, `id`, and `bg`. */
typedef struct {
    const char *name;
    uint8_t id;
    const char *args;
    bool content;
} mui_bundle_tag_t;

/* Makes `mui_bundle_compile_screen()` accept your own tags. The table must stay
 * valid while you compile. Call it again to replace the table, or with NULL and
 * 0 to remove it. Call it from the thread that compiles. */
void mui_bundle_set_tags(const mui_bundle_tag_t *tags, size_t count);

/* Lays out the items. Each one starts on a multiple of 4 bytes in its section,
 * and each section in `file` on a multiple of its value in `align`, which is a
 * power of 2 of at least 4. `align` or a value in it can be 0, which means 4.
 * Returns false, with `out->error`, for two names with one hash and kind, a bad
 * section, or too little memory. Free `out` with `mui_bundle_free()` in both
 * cases. */
bool mui_bundle_write(const mui_bundle_item_t *items, size_t count, const uint32_t align[MUI_BUNDLE_SECTIONS],
                      mui_bundle_image_t *out);
void mui_bundle_free(mui_bundle_image_t *out);

/* The CRC-32 that follows a data asset. `mui_bundle_write()` appends it to each
 * `MUI_BUNDLE_DATA` item, little-endian, and leaves it out of the entry's size.
 * A tool that writes a data asset as a C array appends it too, so that
 * `mui_rt_asset_verify()` works. */
uint32_t mui_bundle_data_crc(const void *data, uint32_t size);

/* The number of a built-in tag, such as `MUI_RT_TAG_LABEL` for "label", or -1. */
int mui_bundle_tag_id(const char *name);

/* What the files of a project use. Start with zeros, and add each file. */
typedef struct {
    uint64_t tags;              /* A bit for each `MUI_RT_TAG_*`. */
    uint32_t needs;             /* The `MUI_RT_NEED_*` bits of the screens. */
    uint16_t script;            /* The `MUI_RT_SCRIPT_*` bits of the script images. */
    uint32_t screens, scripts;  /* How many of each there are. */
    uint32_t script_memory;     /* The bytes that `mui_rt_app_t.script` needs. */
    /* The bytes that `mui_config_t.memory.images` needs for the images of a bundle at
     * their own size. A scaled image needs one row at its scaled width more. */
    uint32_t image_memory;
} mui_bundle_uses_t;

/* Adds a compiled screen, a script image, or a bundle in one file. `extra` is
 * `mui_rt_app_t.script_extra`. Returns false, with `error`, for damaged data, and for
 * data of another version. The functions are in `rt/tools/mui_bundle_uses.c`, which
 * needs `rt/src/mui_sc_vm.c`. */
bool mui_bundle_uses(mui_bundle_uses_t *uses, const void *data, uint32_t size, uint32_t extra, char error[96]);

/* Writes the configuration header of a firmware that has what the files use, and what
 * they can't tell. Returns its text, for `free()`, or NULL if memory runs out. */
char *mui_bundle_conf(const mui_bundle_uses_t *uses);

/* The start of that header, so that a tool can see that it made the file. */
#define MUI_BUNDLE_CONF_HEAD "/* SPDX-License-Identifier: Apache-2.0 */\n" \
                             "/* Made from the screens of a project by mui_screen --conf. Don't edit it: make it again.\n"

#ifdef __cplusplus
}
#endif
#endif
