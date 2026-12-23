// SPDX-License-Identifier: Apache-2.0
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>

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
    struct Task* held = static_cast<struct Task*>(argument);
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

// run() runs 3 time(s) at most: 3 race(s) expected.
int main(int argc, char **argv)
{
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = 0;
    int inner = 0;
    for (int outer = 0; outer < 3; ++outer)
    {
        try
        {
            for (; inner < 1; ++inner)
            {
                seen += run();
                if (argc > 1)
                    throw outer;
            }
        }
        catch (int)
        {
        }
    }
    return seen;
}
