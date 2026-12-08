// SPDX-License-Identifier: Apache-2.0
// This unit's notify counts its calls in a global of its own, apart from holder (#241).
#include "task.h"

int notifications;

void notify(void)
{
    notifications += 1;
}
