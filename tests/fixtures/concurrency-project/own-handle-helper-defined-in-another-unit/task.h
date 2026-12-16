// SPDX-License-Identifier: Apache-2.0
// The task the helper of main.c restarts a thread in, the lock its handles are read under, and the
// helper another unit calls (#241).
#pragma once

#include <pthread.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};

extern pthread_mutex_t handles;

int work(struct Task* task, struct Task* other);
void run_other(void);
