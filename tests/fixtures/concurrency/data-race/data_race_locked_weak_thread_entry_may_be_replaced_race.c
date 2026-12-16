// SPDX-License-Identifier: Apache-2.0
// main starts the thread into the handle of a task and hands it that task. This unit defines the
// thread's entry as a weak symbol that leaves the handle alone, but another definition may replace
// it at link time: the unit rewriter.c of the project fixture
// own-handle-weak-entry-defined-by-another-unit does, and swaps the handle and the spare's under the
// lock every join reads the handles under, then signals. main waits for the signal before its
// join, which then ends the spare, and ends the thread last, through the spare's handle (#241).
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

int shared;
pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
atomic_int swapped;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

__attribute__((weak)) void* rewriting(void* argument)
{
    (void)argument;
    atomic_store_explicit(&swapped, 1, memory_order_release);
    shared += 1;
    return NULL;
}

int main(void)
{
    struct Task task = {0};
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
