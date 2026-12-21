/* SPDX-License-Identifier: Apache-2.0 */
/* The script engine for compiled scripts. It runs the bytecode in a bundle:
 * `onclick="name"` and its siblings call script functions, and scripts read and
 * write the elements of the current screen.
 *
 * Add `rt/sc` to your include path, and build `rt/sc/mui_rt_sc.c` and
 * `rt/sc/mui_sc_vm.c`. `muis` is the only script language.
 * It needs `MUI_RT_SCRIPTS`, `MUI_RT_HANDLERS`, `MUI_RT_IDS`, and `MUI_RT_PAGES`. */
#ifndef MUI_RT_SC_H
#define MUI_RT_SC_H

#include "mui/mui_bundle.h"
#include "mui_sc.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Set every field that you don't use to 0. */
typedef struct {
    /* The variables of the scripts, and, for a bundle in external storage, the
     * copy of the image's first part and the code of one screen. It must stay
     * valid, and start on a multiple of 4 bytes. Leave it NULL to use the script
     * feature's memory, `MUI_RT_MEM_SCRIPT`: its static block, or
     * `memory_size` bytes from your allocator (`MUI_RT_MEM_SCRIPT_SIZE` if 0),
     * which `mui_rt_sc_stop()` frees. */
    void *memory;
    size_t memory_size;
    const mui_sc_board_t *const *boards;    /* `board_api_table` from `mui_board_api`. */
    size_t board_count;
    /* For `persist` variables, as in `mui_sc_hooks_t`. */
    bool (*load)(uint32_t key, void *data, uint32_t size, void *user);
    void (*save)(uint32_t key, const void *data, uint32_t size, void *user);
    void *user;                             /* For `load`, `save`, and `board` functions. */
    uint32_t step_limit;                    /* Instructions for one call. 0 is 1,000,000. */
} mui_rt_sc_config_t;

/* Loads the script image of the bundle, which is the entry "main" of the kind
 * `MUI_BUNDLE_SCRIPT`, and connects the engine to the runtime. `bundle` must
 * stay valid. Call it from the main loop, after `mui_rt_set_bundle()` and before
 * the first `mui_rt_navigate()`.
 *
 * `MUI_SC_E_BOARD` means that the scripts were compiled for other `board`
 * functions than the firmware has: don't use the bundle. `MUI_SC_E_NAME` means
 * that the bundle has no script. */
mui_sc_status_t mui_rt_sc_start(const mui_bundle_t *bundle, const mui_rt_sc_config_t *config);

/* Disconnects the engine. Call it from the main loop. */
void mui_rt_sc_stop(void);

/* The VM, to pass to the `board_raise_<name>()` functions. NULL before
 * `mui_rt_sc_start()` succeeds. */
mui_sc_vm_t *mui_rt_sc_vm(void);

#ifdef __cplusplus
}
#endif
#endif
