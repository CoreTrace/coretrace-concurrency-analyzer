// SPDX-License-Identifier: Apache-2.0
// h30_count_handed_down. Expected: one data race, and one missing join, idle's.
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

static int serve(int count)
{
    int seen = 0;
    for (int i = 0; i < count; ++i)
        seen += run();
    return seen;
}
static int outer(int count)
{
    return serve(count);
}

int main(int argc, char** argv)
{
    (void)argv;
    (void)argc;
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = 0;
    seen = outer(2);
    return seen;
}
