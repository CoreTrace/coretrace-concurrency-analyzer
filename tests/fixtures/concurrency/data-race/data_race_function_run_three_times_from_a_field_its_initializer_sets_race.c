// SPDX-License-Identifier: Apache-2.0
// run, which main calls three times, reads the task's self field, keeps its static task's address
// there, and points at the other task the self field of the task it read, which the initializer
// makes the other task in the first run: the handle the field leads to changes from one run to the
// next. Each run starts the writer, handed the other task, into that handle, reads shared, and
// joins through the same field, which nothing writes between the creation and the join. The writer
// touches only the other task's count, never a handle: each join waits for its own writer, and no
// two writers run at once (#241).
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
static struct Task other;
static struct Task task = {.self = &other};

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

int main(void)
{
    int seen = run();
    seen += run();
    return seen + run();
}
