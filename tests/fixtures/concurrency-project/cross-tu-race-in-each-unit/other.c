// SPDX-License-Identifier: Apache-2.0
// The thread main starts twice: each writes beta while the other may.
#include <stddef.h>

int beta;

void* worker(void* argument)
{
    (void)argument;
    beta += 1;
    return NULL;
}
