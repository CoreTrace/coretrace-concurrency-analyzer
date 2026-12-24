// SPDX-License-Identifier: Apache-2.0
// Other units may name the task, and one of them holds the table of functions the writer calls: one
// of these may replace the handle of the writer. main's join may then not wait for the writer
// (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

struct Task task;
static pthread_t spare;
static int shared;

extern void (*const steps[2])(void);

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    steps[1]();
    shared += 1;
    return argument;
}

int main(void)
{
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    pthread_join(spare, NULL);
    return shared;
}
