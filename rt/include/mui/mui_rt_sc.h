/* SPDX-License-Identifier: Apache-2.0 */
/* The script engine for compiled scripts. It runs the bytecode in a bundle:
 * `onclick="name"` and its siblings call script functions, and scripts read and
 * write the elements of the current screen.
 *
 * `mui_rt_begin()` starts it for you. Use this header to start it yourself, or to
 * raise events with `mui_rt_sc_vm()`. It needs `MUI_USE_SCRIPTS`. */
#ifndef MUI_RT_SC_H
#define MUI_RT_SC_H

#include "mui/mui_bundle.h"
#include "mui/mui_sc.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Set every field that you don't use to 0. */
typedef struct {
    /* The variables and the stack of the scripts, and, for a bundle in external
     * storage, the copy of the image's first part and the code of one screen. It
     * must stay valid. Leave it NULL to allocate `mui_rt_sc_memory_size()` bytes of
     * the kind `MUI_MEM_SCRIPT`, which `mui_rt_sc_stop()` frees. */
    void *memory;
    size_t memory_size;
    uint32_t extra;                         /* As in `mui_rt_sc_memory_size()`. */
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

/* The bytes of memory that the scripts of a bundle need: their variables, and the
 * deepest stack that the compiler found. The compiler can't know the size of an
 * array such as `int v[n]`, or of an array that the firmware passes with an event.
 * Scripts with one of these get `extra` more bytes for them, or 256 if it is 0.
 * Returns 0 if the bundle has no script, or a damaged one. It reads from storage, so
 * call it from the main loop. */
uint32_t mui_rt_sc_memory_size(const mui_bundle_t *bundle, uint32_t extra);

/* Disconnects the engine, and frees its memory. Call it from the main loop. */
void mui_rt_sc_stop(void);

/* The VM, to pass to the `board_raise_<name>()` functions. NULL before
 * `mui_rt_sc_start()` succeeds. */
mui_sc_vm_t *mui_rt_sc_vm(void);

#ifdef __cplusplus
}
#endif
#endif
