// SPDX-License-Identifier: Apache-2.0
// main starts a spare writer, handed the other task, then calls run in a loop of two rounds, and
// joins the spare writer after the loop. Each round of run starts the writer into the handle its
// static task's self field leads to, reads shared and joins through the field; the spare writer
// really runs beside both rounds' writers (#241).
// Expected: three data races: the writer against itself on the other task's count and on
// shared, and run's read of shared against the writer.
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
    pthread_t spare;
    pthread_create(&spare, NULL, writer, &other);
    int seen = 0;
    for (int round = 0; round < 2; ++round)
        seen += run();
    pthread_join(spare, NULL);
    return seen;
}
