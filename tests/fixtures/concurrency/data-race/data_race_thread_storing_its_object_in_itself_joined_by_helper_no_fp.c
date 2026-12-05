// SPDX-License-Identifier: Apache-2.0
// A thread stores the pointer it is handed in a field of the object it designates, and a helper
// joins it, then reads that field. Reading the copy takes reaching the object first, so the store
// hands the object to no one: the join ends the only thread writing it.
// Expected: no diagnostic.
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
    pthread_join(task->thread, NULL);
    seen = task->self == task;
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.thread, NULL, run, &task);
    finish(&task);
    return seen;
}
