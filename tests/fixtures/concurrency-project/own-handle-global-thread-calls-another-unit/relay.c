// SPDX-License-Identifier: Apache-2.0
// This unit's notify calls swap_handles, which the unit swapper.c defines (#241).
#include "task.h"

void swap_handles(void);

void notify(void)
{
    swap_handles();
}
