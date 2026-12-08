// SPDX-License-Identifier: Apache-2.0
// The thread sorts two values with qsort, whose comparator, which this unit defines, compares them
// and writes nothing; the thread then signals. qsort runs the comparator on the thread, which
// leaves its handle alone: main's join ends the thread before main reads shared, and the final
// join ends the spare (#241).
// Expected: nothing.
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

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static int comparing(const void* left, const void* right)
{
    return *(const int*)left - *(const int*)right;
}

static void* sorting(void* argument)
{
    (void)argument;
    int values[2] = {2, 1};
    qsort(values, 2, sizeof values[0], comparing);
    atomic_store_explicit(&swapped, 1, memory_order_release);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&holder.spare, NULL, idle, NULL);
    pthread_mutex_lock(&handles);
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
