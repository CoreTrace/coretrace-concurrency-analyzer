// SPDX-License-Identifier: Apache-2.0
// main destroys, through a function, the semaphore poster posts through another: only the program
// can order the two (#267).
// Expected: one data race, main's call of finish against poster's call of post, and no missing
// join.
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

static void finish(struct Task* one)
{
    sem_destroy(&one->slots);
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
    finish(&task);
    pthread_join(thread, NULL);
    return 0;
}
