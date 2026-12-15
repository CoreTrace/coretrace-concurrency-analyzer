// SPDX-License-Identifier: Apache-2.0
// The helper reads a global pointer for the handle and reads it again for the thread, with only a
// local written between the two reads, where unoptimized code keeps the first one: both reads give
// one pointer. The thread writes the value of the task it is handed, not the handle, so the
// helper's join ends it and nothing races. The thread signals before writing shared, and the
// helper waits for the signal before its join, as where the thread swaps its handle (#241).
// Expected: nothing.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
    struct Task* self;
};

static int shared;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static atomic_int swapped;
static struct Task* current;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    struct Task* task = argument;
    task->value = 1;
    atomic_store_explicit(&swapped, 1, memory_order_release);
    shared += 1;
    return NULL;
}

static int start(void)
{
    struct Task* first = current;
    pthread_create(&first->thread, NULL, writer, current);
    while (!atomic_exchange_explicit(&swapped, 0, memory_order_acquire))
    {
    }
    {
        pthread_mutex_lock(&handles);
        pthread_t joined = first->thread;
        pthread_mutex_unlock(&handles);
        pthread_join(joined, NULL);
    }
    return shared;
}

int main(void)
{
    static struct Task task;
    current = &task;
    pthread_create(&task.spare, NULL, idle, NULL);
    int seen = start();
    {
        pthread_mutex_lock(&handles);
        pthread_t spare = task.spare;
        pthread_mutex_unlock(&handles);
        pthread_join(spare, NULL);
    }
    return seen;
}
