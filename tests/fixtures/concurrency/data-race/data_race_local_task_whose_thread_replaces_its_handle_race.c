// SPDX-License-Identifier: Apache-2.0
// The writer puts the identifier of idle in its own handle: main's join, which reads the handle,
// may wait for idle while the writer still runs (#210, #241, #267).
// Expected: two data races, main's join reading the handle against the writer's write of it, and
// main's read of shared against the writer's increment. One missing join: main joins one of the two
// threads.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    pthread_t spare;
};

static int shared;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    struct Task* task = argument;
    task->thread = task->spare;
    shared += 1;
    return NULL;
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
