// SPDX-License-Identifier: Apache-2.0
// given is a copy of kept: its address is never kept's, so the break is never taken and run makes
// three rounds.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    pthread_t spare;
    struct Task* self;
};

struct Big
{
    long cells[8];
};

static int shared;
static struct Task task;
static struct Task other;
static struct Big kept;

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

static int repeat(const struct Big* given)
{
    const struct Big* where = given;
    int seen = 0;
    for (int round = 0; round < 3; ++round)
    {
        seen += run();
        if (where == &kept)
            break;
    }
    return seen;
}

int main(void)
{
    pthread_create(&other.spare, NULL, idle, NULL);
    return repeat(&kept);
}
