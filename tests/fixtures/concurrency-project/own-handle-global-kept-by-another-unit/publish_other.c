// SPDX-License-Identifier: Apache-2.0
// This unit keeps another global's address in registry (#241).
#include "task.h"

void publish(void)
{
    registry = &other;
}
