// SPDX-License-Identifier: Apache-2.0
// The thread calls a function this unit defines as a weak symbol, which swaps the thread's handle
// and the spare's in a global only this unit names, under the lock main creates the thread and
// reads the handles under; the thread then signals. Another unit may replace the function, but the
// program may run this definition: main's join waits for the signal and ends the spare, and the
// final join of the spare's handle ends the thread (#241).
// Expected: main's read of shared after its join races with calling, and nothing else.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};

static struct Task holder;
static int shared;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static atomic_int swapped;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

__attribute__((weak)) void swapping(void)
{
    pthread_mutex_lock(&handles);
    holder.thread = holder.spare;
    holder.spare = pthread_self();
    pthread_mutex_unlock(&handles);
}

static void* calling(void* argument)
{
    (void)argument;
    swapping();
    atomic_store_explicit(&swapped, 1, memory_order_release);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&holder.spare, NULL, idle, NULL);
    pthread_mutex_lock(&handles); // the swap waits until pthread_create has stored the handle
    pthread_create(&holder.thread, NULL, calling, NULL);
    pthread_mutex_unlock(&handles);
    while (!atomic_exchange_explicit(&swapped, 0, memory_order_acquire))
    {
    }
    pthread_mutex_lock(&handles);
    pthread_t started = holder.thread;
    pthread_mutex_unlock(&handles);
    pthread_join(started, NULL);
    int seen = shared;
    pthread_mutex_lock(&handles);
    pthread_t spare = holder.spare;
    pthread_mutex_unlock(&handles);
    pthread_join(spare, NULL);
    return seen;
}
