// SPDX-License-Identifier: Apache-2.0
// When argc > 1, each round calls run once, then reads shared twice in a loop and leaves the inner
// loop before its step: the second run's writer may still run during the second round's reads.
// Truth: run runs twice; the reads past the second run race with its writer.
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

int main(int argc, char** argv)
{
    (void)argv;
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = 0;
    int inner = 0;
    for (int outer = 0; outer < 2; ++outer)
        for (; inner < 1; ++inner)
        {
            seen += run();
            if (argc > 1)
            {
                for (int spin = 0; spin < 2; ++spin)
                    seen += shared;
                break;
            }
        }
    return seen;
}
