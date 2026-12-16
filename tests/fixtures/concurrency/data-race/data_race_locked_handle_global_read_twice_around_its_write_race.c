// SPDX-License-Identifier: Apache-2.0
// The helper reads a global pointer for the handle, moves the global one element back, and reads it
// again for the thread, which rewrites the handle of the element after the one it is handed: the
// second read is not the first, and the thread's write reaches the handle. The thread swaps its
// handle and the spare's under the lock every join reads the handles under, so neither handle
// races, and then signals; the helper waits for the signal before its join, which ends the spare
// when the thread holds the handle's object, and main ends the thread last, through the spare's
// handle (#241).
// Expected: the helper's read of shared after its join races with rewriting_next, and nothing else.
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

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}
static void* rewriting_next(void* argument)
{
    struct Task* task = argument;
    pthread_mutex_lock(&handles);
    task[1].thread = task[1].spare;
    task[1].spare = pthread_self();
    pthread_mutex_unlock(&handles);
    atomic_store_explicit(&swapped, 1, memory_order_release);
    shared += 1;
    return NULL;
}

static struct Task* current;

static int start(void)
{
    struct Task* first = current;
    current = first - 1;
    pthread_mutex_lock(&handles); // the swap waits until pthread_create has stored the handle
    pthread_create(&first->thread, NULL, rewriting_next, current);
    pthread_mutex_unlock(&handles);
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
    static struct Task tasks[2];
    current = &tasks[1];
    pthread_create(&tasks[1].spare, NULL, idle, NULL);
    int seen = start();
    {
        pthread_mutex_lock(&handles);
        pthread_t spare = tasks[1].spare;
        pthread_mutex_unlock(&handles);
        pthread_join(spare, NULL);
    }
    return seen;
}
