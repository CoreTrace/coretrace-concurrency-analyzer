// SPDX-License-Identifier: Apache-2.0
// poster posts, through a function, the semaphore main waits on through another: the runtime alone
// changes it, and calls on it never conflict (#267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <semaphore.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_cond_t changed;
    sem_t slots;
};

static struct Task task;

static void post(struct Task* one)
{
    sem_post(&one->slots);
}

static void take(struct Task* one)
{
    sem_wait(&one->slots);
}

static void* poster(void* argument)
{
    post(argument);
    return NULL;
}

int main(void)
{
    pthread_t thread;
    pthread_create(&thread, NULL, poster, &task);
    take(&task);
    pthread_join(thread, NULL);
    return 0;
}
