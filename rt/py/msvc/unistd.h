/* A stand-in for the POSIX header that MicroPython includes. It is used only
 * when you build with MSVC. */
#ifndef MG_MSVC_UNISTD_H
#define MG_MSVC_UNISTD_H
#include <io.h>
#include <stddef.h>
typedef intptr_t ssize_t;
#endif
