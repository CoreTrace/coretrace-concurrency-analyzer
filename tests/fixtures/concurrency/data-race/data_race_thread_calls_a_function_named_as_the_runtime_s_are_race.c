// SPDX-License-Identifier: Apache-2.0
// pthread_pool_step is a function of another unit here, not the runtime's: it may put another
// identifier in the handle, which other units name. main's join may then wait for another thread,
// and the writer still run (#267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

void pthread_pool_step(void);

struct Task task;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    pthread_pool_step();
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
