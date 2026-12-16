// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <pthread.h>

struct Task
{
    int value;
    pthread_t thread;
    struct Task* self;
    struct Task* for_peer;
};

extern pthread_t spare;

/* Swaps the thread's handle with the spare's through the copy the thread left in the task, as
   bytes, the way an opaque handle is copied. The caller holds the lock the copy is made under. */
void swap_published(struct Task* task);
