// SPDX-License-Identifier: Apache-2.0
// serve has start start a writer into the handle of its task twice, keeping the identifier of the
// first one, then joins the handle, which waits for the second. main reads shared while the first
// writer may still run, then joins it (#241, #267).
// Expected: two data races, the two writers' increments and main's read of shared against the first
// writer's, and no missing join.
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

static pthread_t serve(struct Task* task)
{
    start(task);
    pthread_t first = task->thread;
    start(task);
    pthread_join(task->thread, NULL);
    return first;
}

int main(void)
{
    struct Task task = {0};
    pthread_t first = serve(&task);
    int seen = shared;
    pthread_join(first, NULL);
    return seen;
}
