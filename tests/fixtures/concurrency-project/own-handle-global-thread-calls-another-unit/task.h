// SPDX-License-Identifier: Apache-2.0
// The globals of main.c, the function its thread calls, which another unit defines, and the
// pointer to its task registry_main.c reads, which another unit sets (#241).
#pragma once

#include <pthread.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};

extern struct Task holder;
extern pthread_mutex_t handles;
extern struct Task* registry;

void notify(void);
