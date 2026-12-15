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

static int helper(void)
{
    return run();
}

static void* runner(void* argument)
{
    (void)argument;
    helper();
    return NULL;
}

int main(void)
{
    pthread_t beside;
    pthread_create(&beside, NULL, runner, NULL);
    int seen = helper();
    seen += helper();
    pthread_join(beside, NULL);
    return seen;
}
