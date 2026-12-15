// SPDX-License-Identifier: Apache-2.0
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    pthread_t spare;
    struct Task* self;
};

static int shared;
static int calls;
static struct Task other;
static struct Task task = {.self = &other};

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
    if (calls++ > 0)
        task.self = &task;
    pthread_create(&task.self->thread, NULL, writer, &other);
    int seen = shared;
    pthread_join(task.self->thread, NULL);
    return seen;
}

int main(void)
{
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = run();
    seen += run();
    return seen + shared;
}
