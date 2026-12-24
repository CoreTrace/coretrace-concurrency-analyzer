// SPDX-License-Identifier: Apache-2.0
// The writer goes back from an element of its task, picked by an index, to the task itself, and
// puts the identifier of idle in its own handle, under the lock main reads it with: an index keeps
// to its array, but what is reached there is larger than the array. main's join may wait for idle
// while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    char text[16];
    pthread_t thread;
    int items[4];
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
    (void)argument;
    pthread_mutex_lock(&guard);
    int index = task.count & 3;
    int* item = &task.items[index];
    struct Task* one = (struct Task*)(void*)((char*)(item - index) - offsetof(struct Task, items));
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
