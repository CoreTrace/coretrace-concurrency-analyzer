// SPDX-License-Identifier: Apache-2.0
// b04_goto. Expected: one data race, and one missing join, idle's or the writer's.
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

int main(void)
{
    task.self = &task;
    pthread_create(&spare, NULL, idle, NULL);
    int start = 1;
again:
    serve(start);
    if (start--)
        goto again;
    pthread_join(task.thread, NULL);
    return shared;
}
