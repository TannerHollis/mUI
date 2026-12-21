/* SPDX-License-Identifier: Apache-2.0 */
/* Finds what the files of a project use, and writes the `mui_conf.h` that has it.
 * It runs on the host. It reads only compiled files: a compiled screen lists its
 * widgets as operations and its features in its head, and so does a script image. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mui/mui_bundle.h"
#include "mui/mui_rt_target.h"
#include "mui/mui_sc.h"

#define OP_NEW 1                        /* as in `mui_screen_write.c` */
#define SCREEN_HEAD 16
#define BUNDLE_HEAD 36
#define BUNDLE_ENTRY 16
#define IMAGE_HEAD 28

static uint32_t rd16(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8; }
static uint32_t rd32(const uint8_t *p) { return rd16(p) | rd16(p + 2) << 16; }

static bool bad(char error[96], const char *why)
{
    snprintf(error, 96, "%s", why);
    return false;
}

static bool add_screen(mui_bundle_uses_t *u, const uint8_t *p, uint32_t size, char error[96])
{
    if (size < SCREEN_HEAD || p[4] != 2 || rd32(p + 8) != size) return bad(error, "a screen is damaged, or is for another version");
    u->needs |= rd16(p + 5) | (uint32_t)p[7] << 16;
    for (uint32_t at = SCREEN_HEAD; at < size; ) {
        if (size - at < 3 || rd16(p + at + 1) > size - at - 3) return bad(error, "a screen is damaged");
        if (p[at] == OP_NEW && rd16(p + at + 1) && p[at + 3] < 64) u->tags |= (uint64_t)1 << p[at + 3];
        at += 3 + rd16(p + at + 1);
    }
    u->screens++;
    return true;
}

static bool add_script(mui_bundle_uses_t *u, const uint8_t *p, uint32_t size, uint32_t extra, char error[96])
{
    const uint32_t memory = size < MUI_SC_HEADER_SIZE ? 0 : mui_sc_memory_size(p, extra);
    if (!memory) return bad(error, "a script image is damaged, or is for another version");
    u->script |= (uint16_t)(p[5] | p[38] << 8);
    if (memory > u->script_memory) u->script_memory = memory;
    u->scripts++;
    return true;
}

/* The bytes of `memory.images` that an image takes at its own size */
static uint32_t image_memory(const uint8_t *p, uint32_t size)
{
    static const uint8_t bits[] = { 32, 1, 4, 8, 16, 24, 32 };  /* `MUI_FMT_*` */
    if (size < IMAGE_HEAD || p[0] != 'M' || p[1] != 'I') return 0;
    const uint32_t type = p[12], bpp = p[13] < sizeof bits ? bits[p[13]] : 32, w = rd16(p + 14);
    uint32_t row, take = 0;
    if (type == MUI_IMG_NATIVE) row = (w * bpp + 7) / 8;
    else if (type == MUI_IMG_NATIVE_A) row = (w * bpp + 7) / 8 + w;
    else if (type == MUI_IMG_ARGB) row = w * 4;
    else row = (w * (type & 15u) + 7) / 8;
    if (p[18] & 1u) take += (row + 7) & ~7u;                            /* compressed: one decoded row */
    if (type >= MUI_IMG_P1) take += (4u * (p[19] + 1u) + 7) & ~7u;      /* the palette, from external storage */
    return take;
}

static bool add_bundle(mui_bundle_uses_t *u, const uint8_t *p, uint32_t size, uint32_t extra, char error[96])
{
    if (size < BUNDLE_HEAD || p[4] != MUI_BUNDLE_VERSION || p[5] != MUI_BUNDLE_SECTIONS || rd32(p + 12) != size ||
        rd16(p + 6) > (size - BUNDLE_HEAD) / BUNDLE_ENTRY)
        return bad(error, "the bundle is damaged, or is for another version");
    bool part = false, whole = false;   /* of the scripts */
    for (uint32_t i = 0; i < rd16(p + 6); i++) {
        const uint8_t *e = p + BUNDLE_HEAD + i * BUNDLE_ENTRY;
        const uint32_t start = e[13] < MUI_BUNDLE_SECTIONS ? rd32(p + 16 + 4 * e[13]) : size, len = rd32(e + 8);
        if (start > size || rd32(e + 4) > size - start || len > size - start - rd32(e + 4)) return bad(error, "the bundle is damaged");
        const uint8_t *data = p + start + rd32(e + 4);
        if ((e[12] == MUI_BUNDLE_SCREEN || e[12] == MUI_BUNDLE_TEMPLATE) && !add_screen(u, data, len, error)) return false;
        if (e[12] == MUI_BUNDLE_SCRIPT) {       /* the code of one screen has no head: the first part lists what it needs */
            if (len < 4 || memcmp(data, "MUSC", 4)) part = true;
            else if (!add_script(u, data, len, extra, error)) return false;
            else whole = true;
        }
        if (e[12] == MUI_BUNDLE_IMAGE) {
            const uint32_t take = image_memory(data, len);
            if (take > u->image_memory) u->image_memory = take;
        }
    }
    if (part && !whole) return bad(error, "the bundle has scripts without their first part");
    return true;
}

bool mui_bundle_uses(mui_bundle_uses_t *uses, const void *data, uint32_t size, uint32_t extra, char error[96])
{
    const uint8_t *p = (const uint8_t *)data;
    error[0] = 0;
    if (size >= 5 && !memcmp(p, "MUV2", 4)) return add_screen(uses, p, size, error);
    if (size >= 5 && !memcmp(p, "MUSC", 4)) return add_script(uses, p, size, extra, error);
    if (size >= 5 && !memcmp(p, "MUB1", 4)) return add_bundle(uses, p, size, extra, error);
    return bad(error, "not a compiled screen, a script image, or a bundle");
}

/* ------------------------------------------------------------- the header */

typedef struct { char *text; size_t len, cap; bool failed; } out_t;

static void say(out_t *o, const char *text)
{
    const size_t n = strlen(text);
    if (o->len + n + 1 > o->cap) {
        char *grown = (char *)realloc(o->text, o->cap = (o->len + n + 1) * 2);
        if (!grown) { o->failed = true; o->len = o->cap = 0; free(o->text); o->text = NULL; return; }
        o->text = grown;
    }
    memcpy(o->text + o->len, text, n + 1);
    o->len += n;
}

static bool is(const char *a, const char *b) { return !strcmp(a, b); }

/* Whether the files use a switch that only they can use. A screen and a script image
 * record what they need, except that scripts also set `opacity` and `touch`. */
static bool used_by(const mui_bundle_uses_t *u, const mui_rt_target_switch_t *s)
{
    const bool scripts = u->scripts || (u->needs & MUI_RT_NEED_SCRIPTS);
    if (is(s->macro, "MUI_USE_PAGES")) return true;             /* `mui_rt_begin()` */
    if (is(s->macro, "MUI_USE_SCRIPTS")) return scripts;
    return (u->needs & s->need) || (u->script & s->script);
}

static bool unknown(const mui_bundle_uses_t *u, const mui_rt_target_switch_t *s, bool image)
{
    const bool scripts = u->scripts || (u->needs & MUI_RT_NEED_SCRIPTS);
    if (strstr(s->requires, "MUI_USE_IMAGE")) return image;
    if (strstr(s->requires, "MUI_USE_SCRIPTS")) return scripts && !u->scripts;  /* a script that you gave no image of */
    if (is(s->macro, "MUI_USE_OPACITY")) return scripts;
    return !s->need || is(s->macro, "MUI_USE_TOUCH_EXTRAS");    /* it also changes what a touch reaches */
}

char *mui_bundle_conf(const mui_bundle_uses_t *uses)
{
    unsigned nt, ns;
    const mui_rt_target_tag_t *t = mui_rt_target_tags(&nt);
    const mui_rt_target_switch_t *s = mui_rt_target_switches(&ns);
    bool image = false;
    char line[256];
    out_t o = { NULL, 0, 0, false };
    say(&o, MUI_BUNDLE_CONF_HEAD
        " * It has what your screens and scripts use. The tool doesn't see your C code. Make\n"
        " * your own choices in a header that includes this one at its end, and name that\n"
        " * header in `MUI_CONFIG_FILE`:\n"
        " *\n"
        " *   #define MUI_USE_CHART 1         your C code makes a chart\n"
        " *   #define MUI_USE_FLICK 0         you don't want flick scrolling\n"
        " *   #include \"mui_conf.h\"          this file, by its name\n"
        " */\n"
        "#ifndef MUI_USE_ALL\n#define MUI_USE_ALL 0\n#endif\n\n"
        "/* What your screens and scripts use */\n");
    for (unsigned i = 0; i < nt; i++) {
        bool first = t[i].macro[0] != 0, used = false;
        for (unsigned k = 0; k < i; k++) first = first && !is(t[k].macro, t[i].macro);
        if (!first) continue;
        for (unsigned k = i; k < nt; k++) {                     /* `row` and `column` share a switch */
            const int id = mui_bundle_tag_id(t[k].name);
            if (is(t[k].macro, t[i].macro) && ((id >= 0 && uses->tags >> id & 1u) || (uses->needs & t[k].need))) used = true;
        }
        if (!used) continue;
        if (is(t[i].macro, "MUI_USE_IMAGE")) image = true;
        snprintf(line, sizeof line, "#define %s 1\n", t[i].macro);
        say(&o, line);
    }
    for (unsigned i = 0; i < ns; i++) {
        if (!used_by(uses, &s[i])) continue;
        snprintf(line, sizeof line, "#define %s 1\n", s[i].macro);
        say(&o, line);
    }
    say(&o, "\n/* What the tool can't tell, so it is on */\n");
    for (unsigned i = 0; i < ns; i++) {
        if (used_by(uses, &s[i]) || !unknown(uses, &s[i], image)) continue;
        snprintf(line, sizeof line, "/* %s */\n#ifndef %s\n#define %s 1\n#endif\n", s[i].enables, s[i].macro, s[i].macro);
        say(&o, line);
    }
    return o.failed ? NULL : o.text;
}
