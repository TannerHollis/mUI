/* SPDX-License-Identifier: Apache-2.0 */
/* The rules of `mui/mui_features.h`: what a switch turns on, and what goes off
 * with it. CMake builds this with different switches, and `WANT` is the result
 * for the five below, as a number of five digits. */
#include <stdio.h>

#include <mui/mui_config.h>

int main(void)
{
    const int got = MUI_USE_LISTBOX * 10000 + MUI_USE_COMBOBOX * 1000 + MUI_USE_PAGES * 100 + MUI_USE_SCRIPTS * 10 + MUI_USE_TIMERS;
    if (got != WANT - 100000) printf("features: %05d, not %05d\n", got, WANT - 100000);
    return got != WANT - 100000;
}
