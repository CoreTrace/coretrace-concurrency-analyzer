// SPDX-License-Identifier: Apache-2.0
// The thread main starts: it calls this unit's copy of race_here.
#include "race.h"

void* worker(void* argument)
{
    (void)argument;
    race_here();
    return NULL;
}
