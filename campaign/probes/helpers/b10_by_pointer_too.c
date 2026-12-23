// SPDX-License-Identifier: Apache-2.0
// b10_by_pointer_too. Expected: one data race, and one missing join, idle's or the writer's.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    struct Task* self;
    struct Task* for_peer;
};

static int shared;
static struct Task task;
static pthread_t spare;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    struct Task* held = argument;
    held->for_peer = held->self;
    shared += 1;
    return NULL;
}

static void serve(int start)
{
    struct Task* held = task.self;
    if (!start)
        held->thread = spare;
    if (start)
        pthread_create(&task.thread, NULL, writer, &task);
}

static void (*volatile again)(int) = serve;

int main(void)
{
    task.self = &task;
    pthread_create(&spare, NULL, idle, NULL);
    serve(1);
    again(0);
    pthread_join(task.thread, NULL);
    return shared;
}
