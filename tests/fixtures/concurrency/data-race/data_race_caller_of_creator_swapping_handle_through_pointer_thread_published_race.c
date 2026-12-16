// SPDX-License-Identifier: Apache-2.0
// main leaves the task's address in its self field and calls a helper starting the thread on the
// task. The thread copies that pointer into for_peer, another field of the task, under the lock
// main reads it under, then waits while main, past the helper's return, keeps the copy it reads
// there in a local and swaps the thread's handle with the spare's through it: main's first join
// waits for the spare while the thread runs on, and main reads shared before joining the thread
// (#241).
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
static pthread_mutex_t copies = PTHREAD_MUTEX_INITIALIZER;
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
    pthread_mutex_lock(&copies);
    task->for_peer = task->self;
    pthread_mutex_unlock(&copies);
    while (!atomic_load_explicit(&changed, memory_order_acquire))
    {
    }
    shared += 1;
    return NULL;
}

/* Moves the handles as bytes, the way an opaque handle is copied. */
static void swap(struct Task* task)
{
    pthread_mutex_lock(&handles);
    pthread_t first;
    memcpy(&first, &task->thread, sizeof first);
    memcpy(&task->thread, &spare, sizeof spare);
    memcpy(&spare, &first, sizeof first);
    pthread_mutex_unlock(&handles);
}

/* Starts the thread on the task it is handed, and returns while it runs. */
static void start(struct Task* task)
{
    pthread_create(&task->thread, NULL, writer, task);
}

int main(void)
{
    struct Task task = {0};
    task.self = &task;
    pthread_create(&spare, NULL, idle, NULL);
    start(&task);
    struct Task* copy = NULL;
    while (copy == NULL)
    {
        pthread_mutex_lock(&copies);
        copy = task.for_peer;
        pthread_mutex_unlock(&copies);
    }
    swap(copy);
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
