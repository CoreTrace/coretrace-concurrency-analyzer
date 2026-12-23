// SPDX-License-Identifier: Apache-2.0
// e04_main_then_helper_guarded. Expected: one race and one missing join: run runs twice.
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

int main(int argc, char** argv)
{
    (void)argv;
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = 0;
    if (argc > 0) seen += run(); seen += first(argc);
    return seen;
}
