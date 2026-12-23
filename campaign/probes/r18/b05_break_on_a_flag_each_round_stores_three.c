// SPDX-License-Identifier: Apache-2.0
// main breaks out of the inner loop on a flag stored once in its body, from the counter: the flag
// changes between rounds. The inner loop runs twice, then the outer one enters it again.
// Truth: 3 races, 1 missing join (idle).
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
    (void)argc;
    (void)argv;
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = 0;
    int inner = 0;
    for (int outer = 0; outer < 2; ++outer)
        for (; inner < 2; ++inner)
        {
            seen += run();
            int stop = inner >= 1;
            if (stop)
                break;
        }
    return seen;
}
