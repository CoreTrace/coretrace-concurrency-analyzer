// SPDX-License-Identifier: Apache-2.0
// both has start start a writer into the handle of its task twice, and returns the identifier of
// the first one. main joins the handle, which names the second, and reads shared while the first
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

static pthread_t both(struct Task* task)
{
    start(task);
    pthread_t first = task->thread;
    start(task);
    return first;
}

int main(void)
{
    struct Task task = {0};
    pthread_t first = both(&task);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(first, NULL);
    return seen;
}
