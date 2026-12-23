// SPDX-License-Identifier: Apache-2.0
// waker wakes, two calls down, a function being handed the condition itself, while main counts in
// the task and wakes the condition too: these calls touch the condition only, and never conflict
// with each other (#267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_cond_t changed;
};

static struct Task task;

static void ring(pthread_cond_t* one)
{
    pthread_cond_broadcast(one);
}

static void wake(struct Task* one)
{
    ring(&one->changed);
}

static void* waker(void* argument)
{
    wake(argument);
    return NULL;
}

int main(void)
{
    pthread_t thread;
    pthread_create(&thread, NULL, waker, &task);
    task.count += 1;
    wake(&task);
    pthread_join(thread, NULL);
    return 0;
}
