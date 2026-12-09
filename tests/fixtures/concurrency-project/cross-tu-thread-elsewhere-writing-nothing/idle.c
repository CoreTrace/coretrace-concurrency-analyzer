// SPDX-License-Identifier: Apache-2.0
// idle's entry: it writes nothing (#241).
#include <stddef.h>

void* idle(void* argument)
{
    (void)argument;
    return NULL;
}
