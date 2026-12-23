// SPDX-License-Identifier: Apache-2.0
// e06_four_helpers_guarded. Expected: three races and one missing join: run runs four times.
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
    if (count > 0)
        return run();
    return 0;
}

static int third(int count)
{
    if (count > 0)
        return run();
    return 0;
}

static int fourth(int count)
{
    if (count > 0)
        return run();
    return 0;
}

int main(int argc, char** argv)
{
    (void)argv;
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = 0;
    seen = first(argc); seen += second(argc); seen += third(argc); seen += fourth(argc);
    return seen;
}
