// SPDX-License-Identifier: Apache-2.0
// run keeps its static task's address in the task's self field and returns at once while a static
// flag is clear; otherwise it points the field it read before at the other task, starts the writer
// into the handle the field leads to, reads shared, and joins through the field. main calls run
// with the flag clear, sets it, and calls run again: the first call, the function's first run,
// starts nothing, and the one writer is joined (#241).
// Expected: one data race, run's read of shared against the writer's increment.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    struct Task* self;
    int count;
};

static int shared;
static struct Task task;
static struct Task other;
static int enabled;

static void* writer(void* argument)
{
    struct Task* held = argument;
    held->count += 1;
    shared += 1;
    return NULL;
}

static int run(void)
{
    struct Task* previous = task.self;
    task.self = &task;
    if (!enabled)
        return 0;
    if (previous != NULL)
        previous->self = &other;
    pthread_create(&task.self->thread, NULL, writer, &other);
    int seen = shared;
    pthread_join(task.self->thread, NULL);
    return seen;
}

int main(void)
{
    run();
    enabled = 1;
    return run();
}
