// SPDX-License-Identifier: Apache-2.0
// bringer returns the address of the task it is handed. main finds it where its join of bringer
// puts it, and hands it to watch, which another unit defines, as report, which the writer calls:
// report may put another identifier in the handle, main's join may then wait for another thread,
// and the writer still run (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

void watch(void* seen);
void report(void);
static struct Task task;
static int shared;

static void* bringer(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    (void)argument;
    report();
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_t first;
    void* brought = NULL;
    pthread_create(&first, NULL, bringer, &task);
    pthread_join(first, &brought);
    watch(brought);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
