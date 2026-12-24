// SPDX-License-Identifier: Apache-2.0
// start returns the identifier of the writer, read under the lock before the writer may replace it,
// and serve hands it on. Before that, it joins what the handle holds once the writer has signalled:
// the writer swapped the two handles of the task under the lock every read of them takes, that join
// ends idle, and the writer may still run when main reads shared (#241, #267).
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

static pthread_t serve(struct Task* task)
{
    pthread_t started = start(task);
    while (!atomic_load_explicit(&swapped, memory_order_acquire))
    {
    }
    pthread_mutex_lock(&handles);
    pthread_t held = task->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(held, NULL);
    return started;
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_t writer = serve(&task);
    int seen = shared;
    pthread_join(writer, NULL);
    return seen;
}
