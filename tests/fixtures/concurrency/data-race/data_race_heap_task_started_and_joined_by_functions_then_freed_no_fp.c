// SPDX-License-Identifier: Apache-2.0
// The task comes from malloc and goes back to free. The writer calls report, which another unit
// defines and which cannot reach the handle: stop's join ends each writer before the next one
// starts and before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stdlib.h>

struct Task
{
    int count;
    pthread_t thread;
};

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
    start(one);
    stop(one);
}

int main(void)
{
    struct Task* task = malloc(sizeof *task);
    if (task == NULL)
        return 1;
    run(task);
    free(task);
    return shared;
}
