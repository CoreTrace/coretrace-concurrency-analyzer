// SPDX-License-Identifier: Apache-2.0
// Unit of main: the handle lies in the global holder, and the thread is handed the pointer the
// static global registry holds, which only this unit writes, through set. set is no static
// function: main calls it with another global, and the other unit, set_holder.c, with holder, so
// registry may hold it when the thread starts. The thread swaps its handle and the spare's under
// the lock every join reads the handles under, so neither handle races, and then signals; main
// waits for the signal before its join, which ends the spare when the thread holds the handle's
// object, and ends the thread last, through the spare's handle (#241).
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

void set_holder(void);
static struct Task* registry;

void set(struct Task* task)
{
    registry = task;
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
    set(&other);
    set_holder();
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
