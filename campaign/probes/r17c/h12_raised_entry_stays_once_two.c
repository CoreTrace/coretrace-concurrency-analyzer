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

// run() runs 2 time(s) at most: 1 race(s) expected.
int main(int argc, char **argv)
{
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = 0;
    int round = 0;
    if (argc > 5)
        goto test;
    goto step;
test:
    seen += run();
    if (round == 1)
        goto step;
    return seen;
step:
    ++round;
    goto test;
    return seen;
}
