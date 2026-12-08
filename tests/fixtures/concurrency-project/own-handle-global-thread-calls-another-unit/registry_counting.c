// SPDX-License-Identifier: Apache-2.0
// This unit points registry at a task only it names, and its notify counts its calls in a global
// only it names, whose address it keeps nowhere (#241).
#include "task.h"

static struct Task stored;
static int notifications;
struct Task* registry = &stored;

void notify(void)
{
    notifications += 1;
}
