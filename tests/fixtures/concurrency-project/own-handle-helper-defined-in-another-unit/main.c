// SPDX-License-Identifier: Apache-2.0
// Unit of the helper: work starts a thread into the handle of its first parameter on its second,
// joins it, then reads shared. The thread swaps its handle and the spare's under the lock every
// join reads the handles under, so neither handle races, and then signals; work waits for the
// signal before reading the handle. When a call hands work one object for both parameters, its
// join ends the spare, and the caller ends the thread through the spare's handle. main hands it
// two objects; another unit calls work too, with what that unit passes (#241).
#include "task.h"

#include <stdatomic.h>
#include <stddef.h>

int shared;

pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static atomic_int swapped;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* rewriting(void* argument)
{
    struct Task* task = argument;
    pthread_mutex_lock(&handles);
    task->thread = task->spare;
    task->spare = pthread_self();
    pthread_mutex_unlock(&handles);
    atomic_store_explicit(&swapped, 1, memory_order_release);
    shared += 1;
    return NULL;
}

int work(struct Task* task, struct Task* other)
{
    pthread_mutex_lock(&handles); // the swap waits until pthread_create has stored the handle
    pthread_create(&task->thread, NULL, rewriting, other);
    pthread_mutex_unlock(&handles);
    while (!atomic_exchange_explicit(&swapped, 0, memory_order_acquire))
    {
    }
    pthread_mutex_lock(&handles);
    pthread_t started = task->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(started, NULL);
    return shared;
}

int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    int seen = work(&task, &other);
    pthread_mutex_lock(&handles);
    pthread_t spare = task.spare;
    pthread_mutex_unlock(&handles);
    pthread_join(spare, NULL);
    run_other();
    return seen;
}
