// SPDX-License-Identifier: Apache-2.0
// main keeps the address of a local task in another one, then starts the writer into the first
// one's handle. The writer puts the identifier of idle there: main's join, which reads the handle,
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
    struct Task* self;
};

static int shared;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* rewriting(void* argument)
{
    struct Task* task = argument;
    task->thread = task->spare;
    shared += 1;
    return NULL;
}

int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    other.self = &task;
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, rewriting, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
