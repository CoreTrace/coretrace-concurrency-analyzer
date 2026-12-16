// SPDX-License-Identifier: Apache-2.0
// run(start) keeps its static task's address in the task's self field and returns at once when
// start is 0; otherwise it points the field it read before at the other task, once an earlier
// call left an address there, starts the writer into the handle the field leads to, reads shared,
// and joins through the field. main calls run(1), run(0), then run(1): the call with 0 starts
// nothing, though it is not the first, and each join waits for its own writer, which touches only
// the other task's count (#241).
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

static void* writer(void* argument)
{
    struct Task* held = argument;
    held->count += 1;
    shared += 1;
    return NULL;
}

static int run(int start)
{
    struct Task* previous = task.self;
    task.self = &task;
    if (!start)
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
    int seen = run(1);
    run(0);
    return seen + run(1);
}
