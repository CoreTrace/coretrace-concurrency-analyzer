// SPDX-License-Identifier: Apache-2.0
// The handle's address is formed from a global pointer, then a call may change the global before
// the thread is handed what it holds: the two reads may give two objects or one (#241). The thread
// swaps its handle and the spare's under the lock the creation and every read of the handles hold,
// then signals; the join waits for the signal before reading the handle. Expected: the race between
// the read of shared after the join and rewriting's write of it, and nothing else.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdlib.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};

static int shared;
static struct Task* registry;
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

/* Writes nothing the handle depends on, but may for all the caller sees. */
static void touch(void)
{
    shared += 0;
}

int main(void)
{
    registry = malloc(sizeof *registry);
    if (registry == NULL)
        return 1;
    pthread_create(&registry->spare, NULL, idle, NULL);
    pthread_t* handle = &registry->thread;
    touch();
    pthread_mutex_lock(&handles); // the swap waits until pthread_create has stored the handle
    pthread_create(handle, NULL, rewriting, registry);
    pthread_mutex_unlock(&handles);
    while (!atomic_exchange_explicit(&swapped, 0, memory_order_acquire))
    {
    }
    {
        pthread_mutex_lock(&handles);
        pthread_t joined = registry->thread;
        pthread_mutex_unlock(&handles);
        pthread_join(joined, NULL);
    }
    int seen = shared;
    {
        pthread_mutex_lock(&handles);
        pthread_t spare = registry->spare;
        pthread_mutex_unlock(&handles);
        pthread_join(spare, NULL);
    }
    return seen;
}
