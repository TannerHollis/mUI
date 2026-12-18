/* What a firmware leaves out, and what a screen needs. A screen records what it
 * uses when a tool compiles it, so a firmware that lacks a feature refuses the
 * screen with a clear error, and a tool such as mUI Studio can fail the build
 * before then.
 *
 * The header has no dependencies, so a C++ program can include it and compile
 * `src/mui_rt_target.c` into its own build. */
#ifndef MUI_RT_TARGET_H
#define MUI_RT_TARGET_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The features of a screen that a firmware can leave out. The bits are in the
 * header of a compiled screen, so they never change. A tag that a firmware doesn't
 * register fails differently, with `MUI_RT_E_TAG`. */
#define MUI_RT_NEED_IDS         0x000001u   /* `id`: `MUI_RT_IDS` */
#define MUI_RT_NEED_HANDLERS    0x000002u   /* `onclick`, `onchange`, `onsubmit`, `onchoice`: `MUI_RT_HANDLERS` */
#define MUI_RT_NEED_STYLE       0x000004u   /* `bg`, `color`, `radius`: `MUI_RT_STYLE_ATTRS` */
#define MUI_RT_NEED_BORDER      0x000008u   /* `border`, `border-color`: `MUI_CFG_BORDER` */
#define MUI_RT_NEED_SHADOW      0x000010u   /* `shadow`: `MUI_CFG_SHADOW` */
#define MUI_RT_NEED_CLASSES     0x000020u   /* `class` and `<style>`: `MUI_RT_CLASSES` */
#define MUI_RT_NEED_PERCENT     0x000040u   /* `w="50%"`: `MUI_RT_PERCENT` */
#define MUI_RT_NEED_SCRIPTS     0x000080u   /* `<script>`: `MUI_RT_SCRIPTS` */
#define MUI_RT_NEED_THEME       0x000100u   /* `theme`: `MUI_RT_THEME` */
#define MUI_RT_NEED_OPACITY     0x000200u   /* `opacity`: `MUI_CFG_OPACITY` */
#define MUI_RT_NEED_TOUCH       0x000400u   /* `touch`: `MUI_CFG_TOUCH_THROUGH` */
#define MUI_RT_NEED_PAGES       0x000800u   /* `goto` and `back`: `MUI_RT_PAGES` */
#define MUI_RT_NEED_PANEL_NONE  0x001000u   /* `bg="none"`: `MUI_CFG_PANEL_NONE` */
#define MUI_RT_NEED_FLEX_ITEM   0x002000u   /* `grow`, `margin`, `self`: `MUI_USE_FLEX` */
#define MUI_RT_NEED_GRID_ITEM   0x004000u   /* `row`, `col`, `row-span`, `col-span`, `cell`: `MUI_USE_GRID` */
#define MUI_RT_NEED_COUNT 15

/* The name of the switch for one bit, such as "MUI_RT_PERCENT", or "?". `bit` is a
 * bit number, 0 to `MUI_RT_NEED_COUNT` - 1. */
const char *mui_rt_need_name(unsigned bit);

/* The features that this build of the runtime has: a mask of `MUI_RT_NEED_*`.
 * Compile `src/mui_rt_target.c` with the switches of your firmware to get
 * the answer for it. */
uint32_t mui_rt_have_mask(void);

#ifdef __cplusplus
}
#endif
#endif
