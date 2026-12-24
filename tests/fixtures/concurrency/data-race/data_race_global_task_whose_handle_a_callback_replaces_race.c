// SPDX-License-Identifier: Apache-2.0
// on_change, which another unit defines, keeps change, which this one hands it, and run_changes,
// which the writer calls, may run it. change then puts the identifier of idle in the writer's
// handle, under the lock main reads it with: main's join may wait for idle while the writer still
// runs (#241, #267).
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

void on_change(void (*run)(void));
void run_changes(void);
static struct Task task;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void* idle(void* argument)
{
    return argument;
}

static void change(void)
{
    pthread_mutex_lock(&guard);
    task.thread = task.spare;
    pthread_mutex_unlock(&guard);
}

static void* writer(void* argument)
{
    (void)argument;
    run_changes();
    shared += 1;
    return NULL;
}

int main(void)
{
    on_change(change);
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_mutex_lock(&guard);
    pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
    return shared;
}
