// SPDX-License-Identifier: Apache-2.0
// The thread hands its task to a helper as the second of two tasks, and the helper calls itself
// with the two swapped, so that the task comes first at the end of the recursion, where the
// first task's handle and spare are swapped, under the lock every read of the handles takes;
// then the thread signals: a join of the handle waits for the signal and ends the spare, and the
// final join of the spare's handle ends the thread.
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

static struct Task task;
static struct Task untouched;
static int shared;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static atomic_int swapped;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void swap_first(struct Task* first, struct Task* second, int depth)
{
    if (depth > 0)
    {
        swap_first(second, first, depth - 1);
        return;
    }
    first->thread = first->spare;
    first->spare = pthread_self();
}

static void* rewriting(void* argument)
{
    pthread_mutex_lock(&handles);
    swap_first(&untouched, argument, 1);
    pthread_mutex_unlock(&handles);
    atomic_store_explicit(&swapped, 1, memory_order_release);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_mutex_lock(&handles); // the swap waits until pthread_create has stored the handle
    pthread_create(&task.thread, NULL, rewriting, &task);
    pthread_mutex_unlock(&handles);
    while (!atomic_exchange_explicit(&swapped, 0, memory_order_acquire))
    {
    }
    {
        pthread_mutex_lock(&handles);
        pthread_t joined = task.thread;
        pthread_mutex_unlock(&handles);
        pthread_join(joined, NULL);
    }
    int seen = shared;
    {
        pthread_mutex_lock(&handles);
        pthread_t spare = task.spare;
        pthread_mutex_unlock(&handles);
        pthread_join(spare, NULL);
    }
    return seen;
}
