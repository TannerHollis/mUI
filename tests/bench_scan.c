/* SPDX-License-Identifier: Apache-2.0 */
/* Measures what each line costs. The numbers are for this computer, and they
 * say nothing about a microcontroller, except which lines are expensive. */
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "scan_scene.h"

#ifdef _WIN32
#include <windows.h>
static double now_us(void)
{
    LARGE_INTEGER f, t;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * 1e6 / (double)f.QuadPart;
}
#else
static double now_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e6 + (double)t.tv_nsec / 1e3;
}
#endif

#define W 640
#define H 480
#define REPEAT 50

int main(void)
{
    static uint32_t line[(MUI_STRIDE(W) * 16 + 3) / 4], work[2048];
    static const int slices[] = { 1, 2, 4, 8, 16 };
    const mui_config_t config = {
        .width = W, .height = H, .video = true, .alloc = malloc, .free = free, .memory.images = MUI_MEM(work),
    };
    if (!mui_begin(&config)) return 1;
    scene_build(W, H);
    mui_scan_unlock();
    for (size_t k = 0; k < sizeof slices / sizeof slices[0]; k++) {
        int n = slices[k], at = 0;
        double worst = 0, total = 0;
        static double best[H];
        for (int y = 0; y < H; y++) best[y] = 1e9;
        for (int r = 0; r < REPEAT; r++) {
            if (!mui_scan_begin()) return 1;
            for (int y = 0; y < H; y += n) {
                double t = now_us();
                mui_scan_lines((int16_t)y, (int16_t)n, line);
                t = now_us() - t;
                if (t < best[y]) best[y] = t;
            }
            mui_scan_end();
        }
        for (int y = 0; y < H; y += n) {
            total += best[y];
            if (best[y] > worst) { worst = best[y]; at = y; }
        }
        printf("%2d lines at a time: average %.2f us a line, worst %.2f us a line (at line %d)\n",
               n, total / H, worst / n, at);
    }
    mui_deinit();
    return 0;
}
