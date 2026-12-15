// SPDX-License-Identifier: Apache-2.0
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

static void* quiet(void* argument)
{
    (void)argument;
    return NULL;
}

static void run(void)
{
    struct Task* held = task.self;
    struct Task* previous = task.self;
    task.self = &task;
    if (previous != NULL)
        previous->self = &other;
    pthread_create(&task.self->thread, NULL, writer, &other);
    pthread_join(held->thread, NULL);
}

int main(void)
{
    pthread_create(&other.thread, NULL, quiet, NULL);
    run();
    run();
    return shared;
}
