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

// run() runs 3 time(s): 3 race(s) expected.
int main(void)
{
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = 0;
    int again = 0;
    if (seen == 0)
        goto loop;
    goto test;
loop:
    for (int round = 0; ((seen += run()), round < 0); ++round)
    {
    }
test:
    if (again++ < 2)
        goto loop;
    return seen;
}
