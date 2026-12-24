// SPDX-License-Identifier: Apache-2.0
// waker wakes, two calls down, a function being handed the condition itself, while main clears the
// task it is in (#267).
// Expected: one data race, main's memset against waker's call of wake, and no missing join.
#include <pthread.h>
#include <stddef.h>
#include <string.h>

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
    memset(&task, 0, sizeof task);
    pthread_join(thread, NULL);
    return 0;
}
