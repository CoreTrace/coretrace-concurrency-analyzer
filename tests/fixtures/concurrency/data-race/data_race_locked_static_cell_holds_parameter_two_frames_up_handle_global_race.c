// SPDX-License-Identifier: Apache-2.0
// The handle lies in a global other units may name, and the thread is handed the pointer a static
// global holds, which only this unit can write: a static helper stores its parameter there, called
// only by another static helper with its own parameter, whose one call passes the handle's global.
// The thread swaps its handle and the spare's under the lock every join reads the handles under, so
// neither handle races, and then signals; main waits for the signal before its join, which ends the
// spare when the thread holds the handle's object, and ends the thread last, through the spare's
// handle (#241).
// Expected: main's read of shared after its join races with rewriting, and nothing else.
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

struct Task holder;
static struct Task other;
static struct Task* registry;

static void keep(struct Task* task)
{
    registry = task;
}

static void set(struct Task* task)
{
    keep(task);
}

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

int main(void)
{
    pthread_create(&holder.spare, NULL, idle, NULL);
    set(&holder);
    pthread_create(&holder.thread, NULL, rewriting, registry);
    while (!atomic_exchange_explicit(&swapped, 0, memory_order_acquire))
    {
    }
    {
        pthread_mutex_lock(&handles);
        pthread_t joined = holder.thread;
        pthread_mutex_unlock(&handles);
        pthread_join(joined, NULL);
    }
    int seen = shared;
    {
        pthread_mutex_lock(&handles);
        pthread_t spare = holder.spare;
        pthread_mutex_unlock(&handles);
        pthread_join(spare, NULL);
    }
    return seen;
}
