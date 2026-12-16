// SPDX-License-Identifier: Apache-2.0
// run, which main calls twice, points its static task's self field at the other task once an
// earlier call left the task's address there, starts the writer into the handle the field leads
// to, reads shared, and joins through the field; the writer touches only the other task's count.
// Between the two calls main starts a spare writer, handed the other task, and joins it after the
// second: the spare writer really runs beside the second call's writer (#241).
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
    int seen = run();
    pthread_create(&spare, NULL, writer, &other);
    seen += run();
    pthread_join(spare, NULL);
    return seen;
}
