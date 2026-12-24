// SPDX-License-Identifier: Apache-2.0
// start saves the address of the task it is handed. Through it, the writer puts the identifier of
// idle in its own handle, under the lock stop reads it with: stop's join may wait for idle while
// the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
    pthread_t spare;
};

static struct Task task;
static struct Task* current;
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
    current->thread = current->spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return NULL;
}

static void start(struct Task* one)
{
    current = one;
    pthread_create(&one->thread, NULL, writer, NULL);
}

static void stop(struct Task* one)
{
    pthread_mutex_lock(&guard);
    pthread_t started = one->thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
}

int main(void)
{
    pthread_create(&task.spare, NULL, idle, NULL);
    start(&task);
    stop(&task);
    return shared;
}
