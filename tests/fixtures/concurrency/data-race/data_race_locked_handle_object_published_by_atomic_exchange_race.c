// SPDX-License-Identifier: Apache-2.0
// main publishes the task's address by an atomic exchange, and the thread, handed nothing, reads it
// back to swap its handle and the spare's there, under the lock every read of the handles takes,
// then signals. The address stored as the exchanged value may come back, so the thread may replace
// its own handle: a join of the handle waits for the signal and ends the spare, and the final join
// of the spare's handle ends the thread (#241).
// Expected: main's read of shared after its join races with rewriting, and nothing else.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};

static struct Task task;
static struct Task* _Atomic slot;
static int shared;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static atomic_int swapped;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* rewriting(void* argument)
{
    (void)argument;
    struct Task* seen = atomic_load(&slot);
    pthread_mutex_lock(&handles);
    seen->thread = seen->spare;
    seen->spare = pthread_self();
    pthread_mutex_unlock(&handles);
    atomic_store_explicit(&swapped, 1, memory_order_release);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&task.spare, NULL, idle, NULL);
    (void)atomic_exchange(&slot, &task);
    pthread_mutex_lock(&handles); // the swap waits until pthread_create has stored the handle
    pthread_create(&task.thread, NULL, rewriting, NULL);
    pthread_mutex_unlock(&handles);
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
