// SPDX-License-Identifier: Apache-2.0
// main puts the address of the task in the first free slot of a table. The writer takes the task
// from there, and puts the identifier of idle in its own handle, under the lock main reads it with:
// main's join may wait for idle while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

struct Slot
{
    int used;
    struct Task* task;
};

static struct Task task;
static struct Slot slots[4];
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void put(struct Task* one)
{
    for (int i = 0; i < 4; ++i)
        if (!slots[i].used)
        {
            slots[i].used = 1;
            slots[i].task = one;
            return;
        }
}

static struct Task* take(void)
{
    for (int i = 0; i < 4; ++i)
        if (slots[i].used)
        {
            slots[i].used = 0;
            return slots[i].task;
        }
    return &task;
}

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    (void)argument;
    pthread_mutex_lock(&guard);
    take()->thread = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return NULL;
}

int main(void)
{
    put(&task);
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_mutex_lock(&guard);
    pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
    return shared;
}
