// SPDX-License-Identifier: Apache-2.0
// start leaves its caller the identifier of the writer, which serve returns after it joined a
// thread of its own. main drops it and joins the handles of the task.
// The writer swaps the two handles of the task it is handed under the lock every read of them
// takes, then signals, and main waits for that signal before its joins: the first one ends idle,
// and the writer may still run (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. No missing join:
// main's last join ends the writer.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    pthread_t spare;
};

static int shared;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static atomic_int swapped;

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

static pthread_t start(struct Task* task)
{
    pthread_mutex_lock(&handles);
    pthread_create(&task->thread, NULL, rewriting, task);
    pthread_t started = task->thread;
    pthread_mutex_unlock(&handles);
    return started;
}

static void join(pthread_t* handle)
{
    pthread_mutex_lock(&handles);
    pthread_t held = *handle;
    pthread_mutex_unlock(&handles);
    pthread_join(held, NULL);
}

static pthread_t serve(struct Task* task)
{
    pthread_t mine;
    pthread_create(&mine, NULL, idle, NULL);
    pthread_t started = start(task);
    pthread_join(mine, NULL);
    return started;
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    (void)serve(&task);
    while (!atomic_load_explicit(&swapped, memory_order_acquire))
    {
    }
    join(&task.thread);
    int seen = shared;
    join(&task.spare);
    return seen;
}
