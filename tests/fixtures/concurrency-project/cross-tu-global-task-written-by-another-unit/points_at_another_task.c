// SPDX-License-Identifier: Apache-2.0
// current leads to a task of this unit (#241, #267).
#include <pthread.h>

struct Task
{
    int count;
    pthread_t thread;
    int rounds;
};

static struct Task other;
struct Task* current = &other;
