// SPDX-License-Identifier: Apache-2.0
// An atomic pointer leads to the first task until main moves it to the second. Through it, the
// writer puts the identifier of idle in the handle of the second task, its own, under the lock main
// reads it with: main's join may wait for idle while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

static struct Task tasks[2];
static _Atomic(struct Task*) next = tasks;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    (void)argument;
    pthread_mutex_lock(&guard);
    atomic_load(&next)->thread = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return NULL;
}

int main(void)
{
    atomic_fetch_add(&next, 1);
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&tasks[1].thread, NULL, writer, NULL);
    pthread_mutex_lock(&guard);
    pthread_t started = tasks[1].thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
    return shared;
}
