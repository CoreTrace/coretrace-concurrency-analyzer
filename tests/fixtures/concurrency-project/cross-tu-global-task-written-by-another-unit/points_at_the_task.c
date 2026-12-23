// SPDX-License-Identifier: Apache-2.0
// current leads to main's task (#241, #267).
#include <pthread.h>

struct Task
{
    int count;
    pthread_t thread;
    int rounds;
};

extern struct Task task;
struct Task* current = &task;
