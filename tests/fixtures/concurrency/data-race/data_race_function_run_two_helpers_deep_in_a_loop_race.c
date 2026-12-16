// SPDX-License-Identifier: Apache-2.0
// run, which main calls through a helper running another one in three rounds of a loop, then
// through the second helper once, keeps its static task's address in the task's self field and,
// once an earlier call left it there, points the field it read before at the other task: the handle
// the field leads to changes from one run to the next. Each run starts the writer, handed the other
// task, into that handle, reads shared, and joins through the same field, which nothing writes
// between the creation and the join. The writer touches only the other task's count, never a
// handle: each join waits for its own writer, and no two writers run at once (#241).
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

static int run(void)
{
    struct Task* previous = task.self;
    task.self = &task;
    if (previous != NULL)
        previous->self = &other;
    pthread_create(&task.self->thread, NULL, writer, &other);
    int seen = shared;
    pthread_join(task.self->thread, NULL);
    return seen;
}

static int inner(void)
{
    return run();
}

static int outer(void)
{
    int seen = 0;
    for (int round = 0; round < 3; ++round)
        seen += inner();
    return seen;
}

int main(void)
{
    return outer() + inner();
}
