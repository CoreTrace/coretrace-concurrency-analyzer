// SPDX-License-Identifier: Apache-2.0
// main calls run in a loop of two rounds. run keeps its static task's address in the task's self
// field and, once an earlier round left it there, points the field it read before at the other
// task; it starts the writer, handed the other task, into the handle the field leads to, reads
// shared, and joins through the field. The writer touches only the other task's count: each round
// joins its own writer before the next starts one (#241).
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

int main(void)
{
    int seen = 0;
    for (int round = 0; round < 2; ++round)
        seen += run();
    return seen;
}
