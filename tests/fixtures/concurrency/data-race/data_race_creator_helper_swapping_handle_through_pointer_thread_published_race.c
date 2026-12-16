// SPDX-License-Identifier: Apache-2.0
// main leaves the task's address in its self field. The thread copies that pointer into for_peer,
// another field of the task, then waits while main, holding the lock the copy is made under, hands
// the task to a helper that reads the copy there and swaps the thread's handle with the spare's
// through it: main's first join waits for the spare while the thread runs on, and main reads
// shared before joining the thread (#241).
// Expected: main's read of shared between its two joins races with writer.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <string.h>

struct Task
{
    int value;
    pthread_t thread;
    struct Task* self;
    struct Task* for_peer;
};

static pthread_t spare;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static atomic_int published;
static atomic_int changed;
static int shared;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    struct Task* task = argument;
    pthread_mutex_lock(&handles);
    task->for_peer = task->self;
    pthread_mutex_unlock(&handles);
    atomic_store_explicit(&published, 1, memory_order_release);
    while (!atomic_load_explicit(&changed, memory_order_acquire))
    {
    }
    shared += 1;
    return NULL;
}

/* Swaps the thread's handle with the spare's through the copy the thread left in the task, as
   bytes, the way an opaque handle is copied. The caller holds handles. */
static void swap_published(struct Task* task)
{
    struct Task* copy = task->for_peer;
    pthread_t first;
    memcpy(&first, &copy->thread, sizeof first);
    memcpy(&copy->thread, &spare, sizeof spare);
    memcpy(&spare, &first, sizeof first);
}

int main(void)
{
    struct Task task = {0};
    task.self = &task;
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, &task);
    while (!atomic_load_explicit(&published, memory_order_acquire))
    {
    }
    pthread_mutex_lock(&handles);
    swap_published(&task);
    pthread_mutex_unlock(&handles);
    atomic_store_explicit(&changed, 1, memory_order_release);
    pthread_mutex_lock(&handles);
    pthread_t first = task.thread;
    pthread_mutex_unlock(&handles);
    pthread_join(first, NULL);
    int seen = shared;
    pthread_mutex_lock(&handles);
    pthread_t second = spare;
    pthread_mutex_unlock(&handles);
    pthread_join(second, NULL);
    return seen;
}
