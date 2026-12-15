/* The MicroPython configuration for the mgui runtime. It uses the minimum
 * feature level and turns on only what scripts for a user interface need.
 * Change it to match your product. See py/mpconfig.h for every option. */
#include <port/mpconfigport_common.h>

#define MICROPY_CONFIG_ROM_LEVEL                (MICROPY_CONFIG_ROM_LEVEL_MINIMUM)

#define MICROPY_ENABLE_COMPILER                 (1)
#define MICROPY_ENABLE_GC                       (1)
#define MICROPY_PY_GC                           (1)
#define MICROPY_PY_SYS                          (0)
#define MICROPY_ENABLE_EXTERNAL_IMPORT          (0)
#define MICROPY_KBD_EXCEPTION                   (0)
#define MICROPY_ERROR_REPORTING                 (MICROPY_ERROR_REPORTING_NORMAL)
#define MICROPY_PY_BUILTINS_FLOAT               (1)
#define MICROPY_FLOAT_IMPL                      (MICROPY_FLOAT_IMPL_FLOAT)
#define MICROPY_PY_BUILTINS_STR_UNICODE         (1)
#define MICROPY_PY_BUILTINS_SLICE               (1)
#define MICROPY_PY_BUILTINS_ENUMERATE           (1)
#define MICROPY_PY_BUILTINS_MIN_MAX             (1)
#define MICROPY_PY_BUILTINS_SET                 (1)
#define MICROPY_PY_ATTRTUPLE                    (1)
#define MICROPY_PY_COLLECTIONS                  (0)
#define MICROPY_PY_MATH                         (0)
#define MICROPY_PY_IO                           (0)
#define MICROPY_PY_STRUCT                       (0)
#define MICROPY_PY___FILE__                     (0)
#define MICROPY_PY_ASYNC_AWAIT                  (0)
#define MICROPY_PY_BUILTINS_PROPERTY            (1)
#define MICROPY_CPYTHON_COMPAT                  (0)
#define MICROPY_FLOAT_USE_NATIVE_FLT16          (0)

/* Windows and Arm Cortex-M are little endian. A big-endian target needs this removed. */
#define MP_ENDIANNESS_LITTLE                    (1)

/* Hosts that use MSVC have no assembly nlr, so fall back to setjmp. */
#if defined(_MSC_VER) || defined(_WIN32)
#define MICROPY_NLR_SETJMP                      (1)
#define MICROPY_GCREGS_SETJMP                   (1)
#endif
