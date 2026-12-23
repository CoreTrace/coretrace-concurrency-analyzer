// SPDX-License-Identifier: Apache-2.0
// A unit starting a thread on the task it is shown, which writes its handle without the lock (#267).
#include "task.h"

#include <stddef.h>

static void* meddler(void* argument)
{
    struct Task* task = argument;
    task->thread = task->spare;
    return NULL;
}

void watch(struct Task* task)
{
    pthread_t meddling;
    pthread_create(&meddling, NULL, meddler, task);
    pthread_detach(meddling);
}
