// SPDX-License-Identifier: Apache-2.0
// A helper is handed a handle and an object apart, and starts its thread into the one on the other,
// both handed down through one more function; main hands it the handle of the object it hands, so
// the thread may replace its own handle (#241). The thread swaps its handle and the spare's under
// the lock the creation and every read of the handles hold, then signals; the join waits for the
// signal before reading the handle. Expected: the race between the read of shared after the join
// and rewriting's write of it, and nothing else.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};

static int shared;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static atomic_int swapped;

/* Gives the spare handle a thread to name. */
static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

/* Swaps its handle and the spare's under the lock, signals, then writes shared. */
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

static void spawn_into(pthread_t* handle, void* (*entry)(void*), struct Task* argument)
{
    pthread_mutex_lock(&handles); // the swap waits until pthread_create has stored the handle
    pthread_create(handle, NULL, entry, argument);
    pthread_mutex_unlock(&handles);
}

static void start(struct Task* task, void* (*entry)(void*))
{
    spawn_into(&task->thread, entry, task);
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    start(&task, rewriting);
    while (!atomic_exchange_explicit(&swapped, 0, memory_order_acquire))
    {
    }
    {
        pthread_mutex_lock(&handles);
        pthread_t joined = task.thread;
        pthread_mutex_unlock(&handles);
        pthread_join(joined, NULL);
    }
    int seen = shared;
    {
        pthread_mutex_lock(&handles);
        pthread_t spare = task.spare;
        pthread_mutex_unlock(&handles);
        pthread_join(spare, NULL);
    }
    return seen;
}
