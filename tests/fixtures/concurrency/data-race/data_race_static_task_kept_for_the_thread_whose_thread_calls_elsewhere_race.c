// SPDX-License-Identifier: Apache-2.0
// main keeps the address of the task under a key other units may read it back with, and the writer
// calls report, which another unit defines: report may put another identifier in the handle, main's
// join may then wait for another thread, and the writer still run (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

void report(void);
extern pthread_key_t key;

static int shared;
static struct Task task;

static void* writer(void* argument)
{
    (void)argument;
    report();
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_setspecific(key, &task);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
