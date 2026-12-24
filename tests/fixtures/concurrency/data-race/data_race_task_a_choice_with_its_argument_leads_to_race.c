// SPDX-License-Identifier: Apache-2.0
// The writer is handed nothing, and falls back on the global task: through it, under the lock main
// reads the handle with, it puts the identifier of idle in its own handle. main's join may wait for
// idle while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    char text[16];
    pthread_t thread;
};

static struct Task task;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    pthread_mutex_lock(&guard);
    struct Task* one = argument != NULL ? argument : &task;
    one->thread = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_mutex_lock(&guard);
    pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
    return shared;
}
