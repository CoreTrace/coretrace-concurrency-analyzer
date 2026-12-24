// SPDX-License-Identifier: Apache-2.0
// The writer sorts through a pointer to qsort, to which it hands the order through another. That
// order puts the identifier of idle in the handle of the writer, under the lock main reads it with:
// main's join may wait for idle while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <pthread.h>
#include <stddef.h>
#include <stdlib.h>

struct Task
{
    int count;
    pthread_t thread;
};

static struct Task task;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static int order(const void* one, const void* other)
{
    task.thread = spare;
    return *(const int*)one - *(const int*)other;
}

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    (void)argument;
    pthread_mutex_lock(&guard);
    int numbers[2] = {2, 1};
    int (*by)(const void*, const void*) = order;
    void (*sort)(void*, size_t, size_t, int (*)(const void*, const void*)) = qsort;
    sort(numbers, 2, sizeof numbers[0], by);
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
