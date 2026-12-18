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
#define MUI_RT_NEED_IDS         0x000001u   /* `id`: `MUI_RT_IDS` */
#define MUI_RT_NEED_HANDLERS    0x000002u   /* `onclick`, `onchange`, `onsubmit`, `onchoice`: `MUI_RT_HANDLERS` */
#define MUI_RT_NEED_STYLE       0x000004u   /* `bg`, `color`, `radius`: `MUI_RT_STYLE_ATTRS` */
#define MUI_RT_NEED_BORDER      0x000008u   /* `border`, `border-color`: `MUI_CFG_BORDER` */
#define MUI_RT_NEED_SHADOW      0x000010u   /* `shadow`: `MUI_CFG_SHADOW` */
#define MUI_RT_NEED_PERCENT     0x000020u   /* `w="50%"`: `MUI_RT_PERCENT` */
#define MUI_RT_NEED_SCRIPTS     0x000040u   /* `<script>`: `MUI_RT_SCRIPTS` */
#define MUI_RT_NEED_THEME       0x000080u   /* `theme`: `MUI_RT_THEME` */
#define MUI_RT_NEED_OPACITY     0x000100u   /* `opacity`: `MUI_CFG_OPACITY` */
#define MUI_RT_NEED_TOUCH       0x000200u   /* `touch`: `MUI_CFG_TOUCH_THROUGH` */
#define MUI_RT_NEED_PAGES       0x000400u   /* `goto` and `back`: `MUI_RT_PAGES` */
#define MUI_RT_NEED_PANEL_NONE  0x000800u   /* `bg="none"`: `MUI_CFG_PANEL_NONE` */
#define MUI_RT_NEED_FLEX_ITEM   0x001000u   /* `grow`, `margin`, `self`: `MUI_USE_FLEX` */
#define MUI_RT_NEED_GRID_ITEM   0x002000u   /* `row`, `col`, `row-span`, `col-span`, `cell`: `MUI_USE_GRID` */
#define MUI_RT_NEED_COUNT 14

/* The name of the switch for one bit, such as "MUI_RT_PERCENT", or "?". `bit` is a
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
    const char *requires;           /* A second switch that it needs, or "". */
    uint16_t flash;                 /* Bytes of flash that leaving it out saves. 0 for a tag that shares code. */
} mui_rt_target_tag_t;

typedef struct {
    const char *macro;              /* Such as "MUI_RT_TIMERS". All of them default to 1. */
    const char *group;              /* "display", "runtime", or "script". */
    const char *requires;           /* Another switch that this one needs, or "". */
    const char *enables;            /* What a screen or script can use when it is on. */
    uint16_t flash;                 /* Bytes of flash that leaving it out saves. */
    int16_t ram;                    /* Bytes of RAM that it saves. */
    uint8_t engine;                 /* 1 if the muis engine needs it: the engine fails to build without it. */
} mui_rt_target_switch_t;

/* The tags that a firmware can register. Returns the table, and sets `*count`.
 * Any context may call it. */
const mui_rt_target_tag_t *mui_rt_target_tags(unsigned *count);

/* The switches that matter. Returns the table, and sets `*count`. Any context
 * may call it. */
const mui_rt_target_switch_t *mui_rt_target_switches(unsigned *count);

#ifdef __cplusplus
}
#endif
#endif
