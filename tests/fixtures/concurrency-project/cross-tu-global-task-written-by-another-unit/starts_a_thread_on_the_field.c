// SPDX-License-Identifier: Apache-2.0
// step hands the field on to a thread it starts, which goes back from the field to the task holding
// it, and puts another identifier in the handle (#241, #267).
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t other;
    int count;
    pthread_t thread;
};

static void* going_back(void* argument)
{
    struct Task* task = (struct Task*)((char*)argument - offsetof(struct Task, count));
    task->thread = task->other;
    return NULL;
}

void step(int* count)
{
    pthread_t further;
    pthread_create(&further, NULL, going_back, count);
    pthread_join(further, NULL);
}
