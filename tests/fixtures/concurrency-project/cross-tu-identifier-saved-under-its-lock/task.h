// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <pthread.h>

struct Task
{
    pthread_t thread;
    pthread_t spare;
};

void watch(struct Task* task);
