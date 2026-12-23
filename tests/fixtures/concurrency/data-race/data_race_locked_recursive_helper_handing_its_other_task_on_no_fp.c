// SPDX-License-Identifier: Apache-2.0
// serve starts the writer into the handle of its first task, on its second, and joins a thread of
// its own. main hands it two tasks, and serve hands both on when it calls itself. The writer swaps
// the handles of the other task: main's join of the first task's handle ends the writer before main
// reads shared (#241, #267).
// Expected: no data race and no missing join.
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

static void join(pthread_t* handle)
{
    pthread_mutex_lock(&handles);
    pthread_t held = *handle;
    pthread_mutex_unlock(&handles);
    pthread_join(held, NULL);
}

static void serve(struct Task* task, struct Task* other, int depth)
{
    if (depth > 0)
    {
        serve(task, other, depth - 1);
        return;
    }
    pthread_t mine;
    pthread_create(&mine, NULL, idle, NULL);
    pthread_mutex_lock(&handles);
    pthread_create(&task->thread, NULL, rewriting, other);
    pthread_mutex_unlock(&handles);
    pthread_join(mine, NULL);
}

int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    serve(&task, &other, 1);
    while (!atomic_load_explicit(&swapped, memory_order_acquire))
    {
    }
    join(&task.thread);
    int seen = shared;
    join(&task.spare);
    return seen;
}
