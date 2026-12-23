// SPDX-License-Identifier: Apache-2.0
// A unit starting main's writer on its own task, whose handle a thread of its own writes without the
// lock (#267).
#include "task.h"

#include <stddef.h>

pthread_t start(struct Task* task);

static struct Task task;

static void* meddler(void* argument)
{
    (void)argument;
    task.thread = task.spare;
    return NULL;
}

void use_start(void)
{
    pthread_t meddling;
    pthread_create(&meddling, NULL, meddler, NULL);
    pthread_join(start(&task), NULL);
    pthread_join(meddling, NULL);
}
