// SPDX-License-Identifier: Apache-2.0
// The thread moves the spare's handle of the next task into that task's handle, under the lock
// every join reads the handles under, and signals; its own handle lies in the first task, apart
// from both. Where a handle is a pointer, the value it moves is one read out of the tasks, put
// back in them: that hands them to no one who could not read them already, and the join of its
// own handle ends it (#241). Expected: nothing.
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
    pthread_mutex_unlock(&handles);
    atomic_store_explicit(&swapped, 1, memory_order_release);
    shared += 1;
    return NULL;
}

static struct Task* current;

static int start(void)
{
    struct Task* first = current;
    pthread_create(&first->thread, NULL, rewriting_next, current);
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
    current = &tasks[0];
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
