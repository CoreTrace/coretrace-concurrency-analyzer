// SPDX-License-Identifier: Apache-2.0
// The thread is handed the first task while its handle lies in the second, and a helper calling
// itself on the next task swaps the second's handle and spare at the end of the recursion, under
// the lock every read of the handles takes, then signals: a join of the handle waits for the
// signal and ends the spare, and the final join of the spare's handle ends the thread.
// Expected: main's read of shared after its join races with rewriting, and nothing else.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};

static struct Task tasks[2];
static int shared;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static atomic_int swapped;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void swap_further(struct Task* task, int depth)
{
    if (depth > 0)
    {
        swap_further(task + 1, depth - 1);
        return;
    }
    task->thread = task->spare;
    task->spare = pthread_self();
}

static void* rewriting(void* argument)
{
    pthread_mutex_lock(&handles);
    swap_further(argument, 1);
    pthread_mutex_unlock(&handles);
    atomic_store_explicit(&swapped, 1, memory_order_release);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&tasks[1].spare, NULL, idle, NULL);
    pthread_mutex_lock(&handles); // the swap waits until pthread_create has stored the handle
    pthread_create(&tasks[1].thread, NULL, rewriting, &tasks[0]);
    pthread_mutex_unlock(&handles);
    while (!atomic_exchange_explicit(&swapped, 0, memory_order_acquire))
    {
    }
    {
        pthread_mutex_lock(&handles);
        pthread_t joined = tasks[1].thread;
        pthread_mutex_unlock(&handles);
        pthread_join(joined, NULL);
    }
    int seen = shared;
    {
        pthread_mutex_lock(&handles);
        pthread_t spare = tasks[1].spare;
        pthread_mutex_unlock(&handles);
        pthread_join(spare, NULL);
    }
    return seen;
}
