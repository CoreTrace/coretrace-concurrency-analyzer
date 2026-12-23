// SPDX-License-Identifier: Apache-2.0
// main clears the whole task while waker signals its condition through a function: the condition is
// no data of the task, but main writes its bytes too (#267).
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

static void wake(struct Task* one)
{
    pthread_cond_signal(&one->changed);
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
