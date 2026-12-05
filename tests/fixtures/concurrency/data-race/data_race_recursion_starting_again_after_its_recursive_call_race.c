// SPDX-License-Identifier: Apache-2.0
// restart recurses, then starts writing into the same handle: one run fills it twice, so the
// thread the recursion left there is overwritten and never joined.
// Expected: main's read of shared races with writing, and the two writing threads race with each
// other.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
};

static int shared;

static void* writing(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static void restart(struct Task* task, int depth)
{
    if (depth > 0)
        restart(task, depth - 1);
    pthread_create(&task->thread, NULL, writing, NULL);
}

int main(void)
{
    struct Task task = {0};
    restart(&task, 1);
    pthread_join(task.thread, NULL);
    int seen = shared;
    return seen;
}
