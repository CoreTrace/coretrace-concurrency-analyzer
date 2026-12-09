// SPDX-License-Identifier: Apache-2.0
// A helper starts the thread on the task whose self field holds the task's address. The thread
// copies that pointer into for_peer, another field of the task, and waits. The helper then reads
// the copy there and starts a peer on it, which only reads the task's value through it and swaps
// nothing: main's first join ends the thread before main reads shared (#241).
// Expected: nothing.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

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

/* Reads the value of the task through the pointer it is handed. */
static void* peer(void* argument)
{
    const struct Task* copy = argument;
    int value = copy->value;
    atomic_store_explicit(&changed, 1, memory_order_release);
    return (void*)(long)value;
}

/* Starts the writer on the task, then a peer on the copy the writer leaves there. */
static void start(struct Task* task, pthread_t* other)
{
    pthread_create(&task->thread, NULL, writer, task);
    while (!atomic_load_explicit(&published, memory_order_acquire))
    {
    }
    pthread_mutex_lock(&handles);
    struct Task* copy = task->for_peer;
    pthread_mutex_unlock(&handles);
    pthread_create(other, NULL, peer, copy);
}

int main(void)
{
    struct Task task = {0};
    task.self = &task;
    pthread_create(&spare, NULL, idle, NULL);
    pthread_t other;
    start(&task, &other);
    pthread_join(other, NULL);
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
