// SPDX-License-Identifier: Apache-2.0
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    pthread_t spare;
    pthread_t last;
    struct Task* self;
    int count;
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
    held->count += 1;
    held->last = held->spare;
    shared += 1;
    return NULL;
}

extern int compare_threads(pthread_t first, pthread_t second);

static int run(void)
{
    struct Task* previous = task.self;
    task.self = &task;
    if (previous != NULL)
        previous->self = &other;
    pthread_create(&task.self->thread, NULL, writer, &other);
    int seen = shared;
    pthread_join(task.self->thread, NULL);
    return seen + compare_threads(other.last, other.spare);
}

int main(void)
{
    pthread_create(&other.spare, NULL, idle, NULL);
    int seen = run();
    seen += run();
    seen += run();
    pthread_join(other.spare, NULL);
    return seen;
}
