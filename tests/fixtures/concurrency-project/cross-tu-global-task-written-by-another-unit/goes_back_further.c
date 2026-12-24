// SPDX-License-Identifier: Apache-2.0
// step_further goes back from the field to the task holding it, and puts another identifier in the
// handle (#241, #267).
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t other;
    int count;
    pthread_t thread;
};

void step_further(int* count)
{
    struct Task* task = (struct Task*)((char*)count - offsetof(struct Task, count));
    task->thread = task->other;
}
