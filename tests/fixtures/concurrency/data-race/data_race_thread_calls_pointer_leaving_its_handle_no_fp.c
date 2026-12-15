// SPDX-License-Identifier: Apache-2.0
// The thread calls, through a global function pointer, a function of this unit that writes
// nothing; the thread then signals. main's join ends the thread before main reads shared, and the
// final join ends the spare (#241).
// Expected: nothing.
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

static void quiet(void)
{
}

static void (*hook)(void) = quiet;

static void* calling(void* argument)
{
    (void)argument;
    hook();
    atomic_store_explicit(&swapped, 1, memory_order_release);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&holder.spare, NULL, idle, NULL);
    pthread_mutex_lock(&handles);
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
