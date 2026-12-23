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

// As r08, the reset really taken, past the second run: run runs three times. Truth: 3 races, 1 missing join.
int main(void)
{
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = 0;
    int resets = 0;
    int round = 0;
    if (seen == 0)
        goto call;
    goto test;
call:
    seen += run();
    if (++resets == 2)
        round = 0;
test:
    if (round++ < 1)
        goto call;
    return resets;
}
