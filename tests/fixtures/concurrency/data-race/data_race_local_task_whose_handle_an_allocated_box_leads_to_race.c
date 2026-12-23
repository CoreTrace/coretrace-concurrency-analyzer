// SPDX-License-Identifier: Apache-2.0
// The writer is handed a box, which comes from malloc and holds the address of the task. Through
// it, and under the lock main reads the handle with, it puts the identifier of idle in its own
// handle: main's join may wait for idle while the writer still runs (#250, #267). malloc is
// declared as on Darwin, where nothing says that what it returns is the address of no other object.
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

void* malloc(size_t size);
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    struct Task** box = argument;
    pthread_mutex_lock(&guard);
    (*box)->thread = (*box)->spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return NULL;
}

int main(void)
{
    struct Task task = {0};
    struct Task** box = malloc(sizeof *box);
    if (box == NULL)
        return 1;
    *box = &task;
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, box);
    pthread_mutex_lock(&guard);
    pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
    return shared;
}
