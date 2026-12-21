/* SPDX-License-Identifier: Apache-2.0 */
/* What a firmware leaves out, and what a screen needs. A screen records what it
 * uses when a tool compiles it, so a firmware that lacks a feature refuses the
 * screen with a clear error, and a tool such as mUI Studio can fail the build
 * before then.
 *
 * The header has no dependencies, so a C++ program can include it and compile
 * `src/mui_rt_target.c` (the masks) and `src/mui_rt_target_tables.c` (the tables) into its
 * own build. */
#ifndef MUI_RT_TARGET_H
#define MUI_RT_TARGET_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The features of a screen that a firmware can leave out. The bits are in the
 * head of a compiled screen, so they change only with the screen's format. The
 * compiler sets a bit for what the screen uses after it applies the style
 * rules, so a `border` from a class counts. A tag that a firmware doesn't
 * register fails differently, with `MUI_RT_E_TAG`. */
#define MUI_RT_NEED_IDS         0x000001u   /* `id`: always there */
#define MUI_RT_NEED_HANDLERS    0x000002u   /* `onclick`, `onchange`, `onsubmit`, `onchoice`: always there */
#define MUI_RT_NEED_STYLE       0x000004u   /* `bg`, `color`, `radius`: `MUI_USE_STYLES` */
#define MUI_RT_NEED_BORDER      0x000008u   /* `border`, `border-color`: `MUI_USE_STYLES` */
#define MUI_RT_NEED_SHADOW      0x000010u   /* `shadow`: `MUI_USE_SHADOW` */
#define MUI_RT_NEED_PERCENT     0x000020u   /* `w="50%"`: always there */
#define MUI_RT_NEED_SCRIPTS     0x000040u   /* `<script>`: `MUI_USE_SCRIPTS` */
#define MUI_RT_NEED_THEME       0x000080u   /* `theme`: `MUI_USE_STYLES` */
#define MUI_RT_NEED_OPACITY     0x000100u   /* `opacity`: `MUI_USE_OPACITY` */
#define MUI_RT_NEED_TOUCH       0x000200u   /* `touch`: `MUI_USE_TOUCH_EXTRAS` */
#define MUI_RT_NEED_PAGES       0x000400u   /* `goto` and `back`: `MUI_USE_PAGES` */
#define MUI_RT_NEED_PANEL_NONE  0x000800u   /* `bg="none"`: always there */
#define MUI_RT_NEED_FLEX_ITEM   0x001000u   /* `grow`, `margin`, `self`: `MUI_USE_FLEX` */
#define MUI_RT_NEED_GRID_ITEM   0x002000u   /* `row`, `col`, `row-span`, `col-span`, `cell`: `MUI_USE_GRID` */
#define MUI_RT_NEED_COUNT 14

/* The features of a script that a firmware can leave out. Give the bits of the
 * switches that your firmware turns off to the script compiler, in
 * `mui_sc_input_t.without` (and `MUI_USE_FLOAT` also as `no_float`). The first use
 * of one is then an error at its line, with the text `MUI_RT_SCRIPT_ERROR` and
 * the switch's name. The bits are in the head of a script image, so they change
 * only with the image's format. */
#define MUI_RT_SCRIPT_FLOAT     0x0001u     /* `float`: `MUI_USE_FLOAT` */
#define MUI_RT_SCRIPT_TIMERS    0x0002u     /* `after()`, `every()`, `cancel()`: `MUI_USE_TIMERS` */
#define MUI_RT_SCRIPT_ANIM      0x0004u     /* `e->animate()`: `MUI_USE_ANIM` */
#define MUI_RT_SCRIPT_ASSETS    0x0008u     /* `asset()` and the functions that read one: `MUI_USE_ASSETS` */
#define MUI_RT_SCRIPT_WATCH     0x0010u     /* `bind`: always there */
#define MUI_RT_SCRIPT_EASING    0x0020u     /* the easings "overshoot" and "bounce": `MUI_USE_ANIM` */
#define MUI_RT_SCRIPT_ARRAYS    0x0040u     /* indexing arrays and copying structs: always there */
#define MUI_RT_SCRIPT_STRINGS   0x0080u     /* `print`, `format`, and the string functions: `MUI_USE_STRINGS` */
#define MUI_RT_SCRIPT_TEMPLATES 0x0100u     /* `template()` and copies of a template: `MUI_USE_TEMPLATES` */
#define MUI_RT_SCRIPT_ATTACH    0x0200u     /* `e->on()` and `e->off()`: always there */
#define MUI_RT_SCRIPT_LISTS     0x0400u     /* `e->items()` and the points of a chart: always there */
#define MUI_RT_SCRIPT_COUNT 11
/* The error of a script that uses a feature that the firmware leaves out, as a
 * `printf()` format whose `%s` is the switch, such as "MUI_USE_STRINGS". */
#define MUI_RT_SCRIPT_ERROR "this firmware leaves this out: it is built with `%s=0`"

/* The name of the switch for one bit, such as "MUI_USE_SHADOW", or "?"
 * for a feature that is always there. `bit` is a
 * bit number, 0 to `MUI_RT_NEED_COUNT` - 1. */
const char *mui_rt_need_name(unsigned bit);

/* The features that this build of the runtime has: a mask of `MUI_RT_NEED_*`.
 * Compile `src/mui_rt_target.c` with the switches of your firmware to get
 * the answer for it. */
uint32_t mui_rt_have_mask(void);

/* ----------------------------------------------------- what a firmware can leave out
 *
 * The tables below are plain data. They list every tag and every switch that
 * decides what the runtime includes, with the dependencies between them and
 * what each costs in flash on a Cortex-M0+ at `-Os`. A tool such as mUI Studio
 * reads them to offer the choices, to write a registration list and a config
 * header, and to fail a build whose screens use something that it left out.
 *
 * A switch of a group depends on another when `requires` names it: turning the
 * other off turns this one off. The costs come from `tests/arm_all` and
 * `rt/tools/size_matrix.py`: the flash that the firmware saves when only this
 * switch is off, not a sum. Two switches that share code save less together. */

typedef struct {
    const char *name;               /* The element name in markup, such as "label". */
    const char *symbol;             /* The C name of its `mui_rt_tag_t`, such as "mui_rt_tag_label". */
    const char *macro;              /* The switch that builds its widget, or "" if it is always there. */
    const char *requires;           /* The other switches that it needs, separated by spaces, or "". */
    uint16_t flash;                 /* Bytes of flash that leaving it out saves. 0 for a tag that shares code. */
    uint32_t need;                  /* The `MUI_RT_NEED_*` bits of the attributes that its children get, or 0. */
} mui_rt_target_tag_t;

typedef struct {
    const char *macro;              /* Such as "MUI_USE_TIMERS". All of them default to 1. */
    const char *group;              /* "display", "runtime", or "script". */
    const char *requires;           /* The switches that it needs, separated by spaces, or "". */
    const char *enables;            /* What a screen or script can use when it is on. */
    uint16_t flash;                 /* Bytes of flash that leaving it out saves. */
    int16_t ram;                    /* Bytes of RAM that it saves. */
    uint8_t engine;                 /* 1 if the muis engine needs it: the engine fails to build without it. */
    uint32_t need;                  /* The `MUI_RT_NEED_*` bits of a screen that it allows, or 0: a screen that uses one fails to load without it. */
    uint16_t script;                /* The `MUI_RT_SCRIPT_*` bits of a script that it allows, or 0: give them to the compiler in `without` when it is off. */
} mui_rt_target_switch_t;

/* Where a tool can check a limit before the board does */
#define MUI_RT_CHECK_RUN 0          /* Only at run time: it depends on what the scripts and the user do. */
#define MUI_RT_CHECK_SCREEN 1       /* In one screen's markup, or in its compiled head. */
#define MUI_RT_CHECK_SCRIPT 2       /* In the source of a script. */
#define MUI_RT_CHECK_PROJECT 3      /* Across the project: its pages, its fonts, or the firmware's settings. */

/* Where a limit's units take RAM, so that a small board can lower the limits that cost the most */
#define MUI_RT_COST_NONE 0          /* Nowhere on the board: a limit of the compiler, a size that the firmware gives, or one that costs nothing. */
#define MUI_RT_COST_STATIC 1        /* Static RAM, always, used or not. `size_matrix.py limits` measures it. */
#define MUI_RT_COST_STACK 2         /* The stack, while a load, a layout, or a script call runs. */
#define MUI_RT_COST_MEMORY 3        /* The screen's memory, `MUI_RT_MEM_SCREEN`, in each element that uses it. */

typedef struct {
    const char *macro;              /* The macro that sets it, such as "MUI_MAX_TIMERS", or "" for a value that the firmware gives at run time or a fixed one. */
    const char *group;              /* "display", "runtime", "script", "firmware" (given at run time), or "compiler" (on your computer). */
    const char *name;               /* What it limits, in plain words. */
    int32_t value;                  /* The default, or the fixed value. 0 for a value that only the firmware gives. */
    uint8_t check;                  /* `MUI_RT_CHECK_*`. */
    const char *over;               /* What happens past it. */
    uint8_t cost;                   /* `MUI_RT_COST_*`: where one more unit takes RAM. */
    uint16_t each;                  /* The bytes of RAM that one more unit takes on a 32-bit board, or 0. */
} mui_rt_target_limit_t;

/* A named set of switches to turn off, with the size of the firmware it makes */
typedef struct {
    const char *name;               /* "Minimal", "Standard", or "Full". */
    const char *about;              /* What it is for, in plain words. */
    const char *off;                /* The `MUI_USE_*` and other switches that it turns off, separated by spaces. It includes each switch that needs one that is off. */
    uint8_t engine;                 /* 1 if it has the muis engine, for scripts. */
    uint32_t flash;                 /* Bytes of flash of `tests/arm_all` on a Cortex-M0+, measured by `rt/tools/size_matrix.py presets`. */
    uint32_t ram;                   /* Bytes of static RAM of the same firmware, without its pool. */
} mui_rt_target_preset_t;

/* A memory profile: the mode of each feature, `MUI_RT_MEM_STATIC` or
 * `MUI_RT_MEM_ALLOC`, that `MUI_RT_MEM_PROFILE` sets. A firmware's own
 * `MUI_RT_MEM_<FEATURE>` macro overrides one. */
typedef struct {
    const char *name;               /* "Constrained", "Standard", or "Dynamic". */
    const char *macro;              /* The value of `MUI_RT_MEM_PROFILE`, such as "MUI_RT_MEM_STANDARD". */
    const char *about;              /* Who it is for, in plain words. */
    uint8_t screen, image, display, storage, script;
} mui_rt_target_mem_profile_t;

/* The tags that a firmware can register. Returns the table, and sets `*count`.
 * Any context may call it. */
const mui_rt_target_tag_t *mui_rt_target_tags(unsigned *count);

/* The switches that matter. Returns the table, and sets `*count`. Any context
 * may call it. */
const mui_rt_target_switch_t *mui_rt_target_switches(unsigned *count);

/* The limits that a firmware sets, or that it has, with their defaults.
 * Returns the table, and sets `*count`. Any context may call it. */
const mui_rt_target_limit_t *mui_rt_target_limits(unsigned *count);

/* The presets, from the smallest to the largest. Returns the table, and sets
 * `*count`. Any context may call it. */
const mui_rt_target_preset_t *mui_rt_target_presets(unsigned *count);
/* Returns the memory profiles, the default first. */
const mui_rt_target_mem_profile_t *mui_rt_target_mem_profiles(unsigned *count);

#ifdef __cplusplus
}
#endif
#endif
