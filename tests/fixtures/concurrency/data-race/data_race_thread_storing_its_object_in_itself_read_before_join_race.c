// SPDX-License-Identifier: Apache-2.0
// A thread stores the pointer it is handed in a field of the object it designates, and a helper
// reads that field before joining it.
// Expected: one data race, the helper's read of the field against the thread's store.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    struct Task* self;
};

static int seen;

static void* run(void* argument)
{
    struct Task* task = argument;
    task->self = task;
    return NULL;
}

static void finish(struct Task* task)
{
    seen = task->self == task;
    pthread_join(task->thread, NULL);
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.thread, NULL, run, &task);
    finish(&task);
    return seen;
}
