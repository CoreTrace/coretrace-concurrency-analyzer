// SPDX-License-Identifier: Apache-2.0
// The globals of main.c, and the function another unit defines to publish one of them (#241).
#pragma once

#include <pthread.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};

extern struct Task holder;
extern struct Task other;
extern struct Task* registry;

void publish(void);
