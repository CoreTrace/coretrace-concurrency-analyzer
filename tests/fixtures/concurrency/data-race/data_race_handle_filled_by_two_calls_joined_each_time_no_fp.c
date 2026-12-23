// SPDX-License-Identifier: Apache-2.0
// serve has start start a writer into the handle of its task and joins it, twice: no writer is left
// when main reads shared, nor when the other one starts (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int rounds;
    pthread_t thread;
};

static int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static void start(struct Task* task)
{
    pthread_create(&task->thread, NULL, writer, NULL);
}

static void serve(struct Task* task)
{
    start(task);
    pthread_join(task->thread, NULL);
    start(task);
    pthread_join(task->thread, NULL);
}

int main(void)
{
    struct Task task = {0};
    serve(&task);
    return shared;
}
