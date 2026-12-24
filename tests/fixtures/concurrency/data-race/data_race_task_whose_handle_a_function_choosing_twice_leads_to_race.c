// SPDX-License-Identifier: Apache-2.0
// main has a function pick one of two pointers, then one of that and a third, and puts the address
// of the task there. Through the first of them, the writer puts the identifier of idle in its own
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
};

static struct Task task;
static struct Task* first;
static struct Task* second;
static struct Task* third;
static int number;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static struct Task** pick(struct Task** one, struct Task** other)
{
    return number > 1 ? other : one;
}

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    (void)argument;
    pthread_mutex_lock(&guard);
    first->thread = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return NULL;
}

int main(void)
{
    *pick(pick(&first, &second), &third) = &task;
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_mutex_lock(&guard);
    pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
    return shared;
}
