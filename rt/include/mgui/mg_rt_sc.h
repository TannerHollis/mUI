/* The script engine for compiled scripts. It runs the bytecode in a bundle:
 * `onclick="name"` and its siblings call script functions, and scripts read and
 * write the elements of the current screen.
 *
 * Add `rt/sc` to your include path, and build `rt/sc/mg_rt_sc.c` and
 * `rt/sc/mg_sc_vm.c`. It replaces TinyScript: a firmware uses one of the two.
 * It needs `MG_RT_SCRIPTS`, `MG_RT_HANDLERS`, `MG_RT_IDS`, and `MG_RT_PAGES`. */
#ifndef MG_RT_SC_H
#define MG_RT_SC_H

#include "mgui/mg_bundle.h"
#include "mg_sc.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Set every field that you don't use to 0. */
typedef struct {
    /* The variables of the scripts, and, for a bundle in external storage, the
     * copy of the image's first part and the code of one screen. It must stay
     * valid, and start on a multiple of 4 bytes. */
    void *memory;
    size_t memory_size;
    const mg_sc_board_t *const *boards;     /* `board_api_table` from `mg_board_api`. */
    size_t board_count;
    /* For `persist` variables, as in `mg_sc_hooks_t`. */
    bool (*load)(uint32_t key, void *data, uint32_t size, void *user);
    void (*save)(uint32_t key, const void *data, uint32_t size, void *user);
    void *user;                             /* For `load`, `save`, and `board` functions. */
    uint32_t step_limit;                    /* Instructions for one call. 0 is 1,000,000. */
} mg_rt_sc_config_t;

/* Loads the script image of the bundle, which is the entry "main" of the kind
 * `MG_BUNDLE_SCRIPT`, and connects the engine to the runtime. `bundle` must
 * stay valid. Call it from the main loop, after `mg_rt_set_bundle()` and before
 * the first `mg_rt_navigate()`.
 *
 * `MG_SC_E_BOARD` means that the scripts were compiled for other `board`
 * functions than the firmware has: don't use the bundle. `MG_SC_E_NAME` means
 * that the bundle has no script. */
mg_sc_status_t mg_rt_sc_start(const mg_bundle_t *bundle, const mg_rt_sc_config_t *config);

/* Disconnects the engine. Call it from the main loop. */
void mg_rt_sc_stop(void);

/* The VM, to pass to the `board_raise_<name>()` functions. NULL before
 * `mg_rt_sc_start()` succeeds. */
mg_sc_vm_t *mg_rt_sc_vm(void);

#ifdef __cplusplus
}
#endif
#endif
