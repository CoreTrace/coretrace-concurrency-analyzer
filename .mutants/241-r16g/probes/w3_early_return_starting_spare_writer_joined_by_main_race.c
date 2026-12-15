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

static pthread_t spare;

static void start_spare_writer(void)
{
    pthread_create(&spare, NULL, writer, &other);
}

static int run(int start)
{
    struct Task* previous = task.self;
    task.self = &task;
    if (!start)
    {
        start_spare_writer();
        return 0;
    }
    if (previous != NULL)
        previous->self = &other;
    pthread_create(&task.self->thread, NULL, writer, &other);
    int seen = shared;
    pthread_join(task.self->thread, NULL);
    return seen;
}

int main(void)
{
    run(0);
    int seen = run(1);
    pthread_join(spare, NULL);
    return seen;
}
