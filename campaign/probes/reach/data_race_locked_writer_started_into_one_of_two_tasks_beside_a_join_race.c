// SPDX-License-Identifier: Apache-2.0
// serve has start start the writer into the handle of the task index names, then starts and joins a
// thread of its own.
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

static void start(struct Task* task, struct Task* other)
{
    pthread_mutex_lock(&handles);
    pthread_create(&task->thread, NULL, rewriting, other);
    pthread_mutex_unlock(&handles);
}

static void join(pthread_t* handle)
{
    pthread_mutex_lock(&handles);
    pthread_t held = *handle;
    pthread_mutex_unlock(&handles);
    pthread_join(held, NULL);
}

static void serve(struct Task* tasks, int index)
{
    start(&tasks[index], &tasks[index]);
    pthread_t mine;
    pthread_create(&mine, NULL, idle, NULL);
    pthread_join(mine, NULL);
}

int main(int argc, char** argv)
{
    (void)argv;
    struct Task tasks[2] = {0};
    const int index = argc > 1;
    pthread_create(&tasks[index].spare, NULL, idle, NULL);
    serve(tasks, index);
    while (!atomic_load_explicit(&swapped, memory_order_acquire))
    {
    }
    join(&tasks[index].thread);
    int seen = shared;
    join(&tasks[index].spare);
    return seen;
}
