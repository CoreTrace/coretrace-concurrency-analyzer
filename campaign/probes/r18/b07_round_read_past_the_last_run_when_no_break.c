// SPDX-License-Identifier: Apache-2.0
// Each round reads shared, then the inner loop calls run, leaving it at once when argc > 1 does not
// hold. When it holds, both runs come in the first round, and the second round reads shared while
// the second run's writer may still run.
// Truth: run runs twice; the second round's read races with the second writer when argc > 1.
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
    {
        seen += shared;
        for (; inner < 2; ++inner)
        {
            seen += run();
            if (argc > 1)
            {
            }
            else
                break;
        }
    }
    return seen;
}
