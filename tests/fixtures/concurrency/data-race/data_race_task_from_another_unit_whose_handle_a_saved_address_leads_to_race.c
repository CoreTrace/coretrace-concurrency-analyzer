// SPDX-License-Identifier: Apache-2.0
// run, which only another unit calls, saves the address of the task it is handed. Through it, the
// writer puts the identifier in spare, which no thread has, in its own handle, under the lock run
// reads it with: run's join may fail, and the reader start while the writer still runs (#241,
// #267).
// Expected: one data race, the reader's read of shared against the writer's increment, and no
// missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

void run(struct Task* one);
static struct Task* current;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    pthread_mutex_lock(&guard);
    current->thread = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return NULL;
}

static void* reader(void* argument)
{
    (void)argument;
    return shared != 0 ? NULL : &shared;
}

void run(struct Task* one)
{
    pthread_t second;
    current = one;
    pthread_create(&one->thread, NULL, writer, NULL);
    pthread_mutex_lock(&guard);
    pthread_t started = one->thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
    pthread_create(&second, NULL, reader, NULL);
    pthread_join(second, NULL);
}
