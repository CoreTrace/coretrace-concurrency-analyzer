// SPDX-License-Identifier: Apache-2.0
// e09_exclusive_helpers_of_other_shapes. Expected: none, and one missing join: run runs once.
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

static int first(int count)
{
    if (count > 0)
        return run();
    return 0;
}

static int second(int count)
{
    if (count <= 0)
        return 0;
    return run();
}

int main(int argc, char** argv)
{
    (void)argv;
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = 0;
    if (argc > 1) seen = first(argc); else seen = second(argc);
    return seen;
}
