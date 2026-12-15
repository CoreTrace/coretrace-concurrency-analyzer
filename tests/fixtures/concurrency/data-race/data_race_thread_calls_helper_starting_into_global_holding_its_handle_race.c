// SPDX-License-Identifier: Apache-2.0
// main saves the thread's identifier under the lock it creates the thread under; the thread calls a
// helper this unit defines, which starts idle into the global holding the thread's own handle
// under that lock, then signals. The creation alone writes the handle: main's join of the handle
// waits for idle, and the join of the saved identifier ends the thread (#241).
// Expected: main's read of shared after its join of the handle races with restarting, and nothing
// else.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
};

struct Task task;
static int shared;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static atomic_int signalled;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void restart(void)
{
    pthread_mutex_lock(&handles);
    pthread_create(&task.thread, NULL, idle, NULL);
    pthread_mutex_unlock(&handles);
}

static void* restarting(void* argument)
{
    (void)argument;
    restart();
    atomic_store_explicit(&signalled, 1, memory_order_release);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_mutex_lock(&handles);
    pthread_create(&task.thread, NULL, restarting, NULL);
    pthread_t saved = task.thread;
    pthread_mutex_unlock(&handles);
    while (!atomic_exchange_explicit(&signalled, 0, memory_order_acquire))
    {
    }
    pthread_mutex_lock(&handles);
    pthread_t started = task.thread;
    pthread_mutex_unlock(&handles);
    pthread_join(started, NULL);
    int seen = shared;
    pthread_join(saved, NULL);
    return seen;
}
