// SPDX-License-Identifier: Apache-2.0
// The handle is the first field of the task, whose address it shares. The writer exchanges it, by
// the task's name, with the one of idle: main's first join may wait for idle while the writer still
// runs, and the second one for the writer (#249, #267).
// Expected: three data races, each of main's joins reading a handle against the writer's write of
// it, and main's read of shared against the writer's increment, and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    pthread_t spare;
};

static int shared;
static struct Task task;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    (void)argument;
    pthread_t mine = task.thread;
    task.thread = task.spare;
    task.spare = mine;
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(task.spare, NULL);
    return seen;
}
