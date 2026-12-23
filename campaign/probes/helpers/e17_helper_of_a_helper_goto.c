// SPDX-License-Identifier: Apache-2.0
// e17_helper_of_a_helper_goto. Expected: three data races, and one missing join: run runs three times.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    pthread_t spare;
    struct Task* self;
};

static int shared;
static struct Task task;
static struct Task other;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    struct Task* held = argument;
    held->thread = held->spare;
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
    pthread_join(task.self->thread, NULL);
    return shared;
}

static int step(void)
{
    return run();
}

static int serve(int n)
{
    int seen = 0;
    (void)n; int i = 0; again: seen += step(); if (++i < 3) goto again;
    return seen;
}

int main(int argc, char** argv)
{
    (void)argv;
    (void)argc;
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = 0;
    seen = serve(argc);
    return seen;
}
