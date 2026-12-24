// SPDX-License-Identifier: Apache-2.0
// The writer puts the identifier of idle in the handle of the worker an index picks, through a
// function, under the lock main reads its handle with: that worker may be the writer, and main's
// join wait for idle while it still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <pthread.h>
#include <stddef.h>

struct Worker
{
    int done;
    pthread_t thread;
    char name[8];
};

static struct Worker workers[4];
static int next;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void* idle(void* argument)
{
    return argument;
}

static void replace(struct Worker* one)
{
    one->thread = spare;
}

static void* writer(void* argument)
{
    (void)argument;
    pthread_mutex_lock(&guard);
    replace(&workers[next & 3]);
    pthread_mutex_unlock(&guard);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&workers[1].thread, NULL, writer, NULL);
    pthread_mutex_lock(&guard);
    pthread_t started = workers[1].thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
    return shared;
}
