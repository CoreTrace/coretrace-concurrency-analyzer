// SPDX-License-Identifier: Apache-2.0
// The task comes from malloc, and a pointer other units read leads to it. The writer calls report,
// which another unit defines: report may put another identifier in the handle, stop's join may then
// wait for another thread, and the writer still run when main reads shared (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <stdlib.h>

struct Task
{
    int count;
    pthread_t thread;
};

struct Task* shown;
void report(void);
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    report();
    shared += 1;
    return NULL;
}

static void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, writer, NULL);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

static void run(struct Task* one)
{
    start(one);
    stop(one);
}

int main(void)
{
    struct Task* task = malloc(sizeof *task);
    if (task == NULL)
        return 1;
    shown = task;
    run(task);
    free(task);
    return shared;
}
