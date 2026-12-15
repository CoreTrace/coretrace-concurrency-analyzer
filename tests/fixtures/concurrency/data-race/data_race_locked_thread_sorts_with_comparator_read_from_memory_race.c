// SPDX-License-Identifier: Apache-2.0
// The thread sorts two values with qsort, handing it the comparator a global function pointer
// holds: that comparator, which this unit defines, swaps the thread's handle and the spare's in the
// global holding them, once, under the lock main creates the thread and reads the handles under;
// the thread then signals. main's join waits for the signal and ends the spare, and the final join
// of the spare's handle ends the thread (#241).
// Expected: main's read of shared after its join races with sorting, and nothing else.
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

static struct Task holder;
static int shared;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static atomic_int swapped;
static int swaps;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static int swapping(const void* left, const void* right)
{
    if (swaps++ == 0)
    {
        pthread_mutex_lock(&handles);
        holder.thread = holder.spare;
        holder.spare = pthread_self();
        pthread_mutex_unlock(&handles);
    }
    return *(const int*)left - *(const int*)right;
}

static int (*order)(const void*, const void*) = swapping;

static void* sorting(void* argument)
{
    (void)argument;
    int values[2] = {2, 1};
    qsort(values, 2, sizeof values[0], order);
    atomic_store_explicit(&swapped, 1, memory_order_release);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&holder.spare, NULL, idle, NULL);
    pthread_mutex_lock(&handles); // the swap waits until pthread_create has stored the handle
    pthread_create(&holder.thread, NULL, sorting, NULL);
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
