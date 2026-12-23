// SPDX-License-Identifier: Apache-2.0
// The writer is handed its task and puts the identifier of idle in one of two handles of it,
// whichever a condition picks, under the lock main reads its own with: one of them is its own.
// main's join may wait for idle while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    int seen;
    pthread_t thread;
    pthread_t other;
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
    struct Task* mine = argument;
    pthread_mutex_lock(&guard);
    pthread_t* one = mine->count > 0 ? &mine->other : &mine->thread;
    *one = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_mutex_lock(&guard);
    pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
    return shared;
}
