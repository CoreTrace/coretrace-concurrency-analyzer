// SPDX-License-Identifier: Apache-2.0
// both has start start a writer into the handle of each of its two tasks, and serve then joins the
// thread the first one holds, which may be idle: neither writer is known to have ended.
// Each writer swaps the two handles of its task under the lock every read of them takes, before it
// signals. main waits for a signal, reads shared, then joins the four handles left (#241, #267).
// Expected: two data races, the two writers' increments and main's read of shared against theirs,
// and no missing join.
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
    atomic_fetch_add_explicit(&swapped, 1, memory_order_release);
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

static void both(struct Task* one, struct Task* two)
{
    start(one, one);
    start(two, two);
}

static void serve(struct Task* one, struct Task* two)
{
    both(one, two);
    while (!atomic_load_explicit(&swapped, memory_order_acquire))
    {
    }
    pthread_mutex_lock(&handles);
    pthread_t held = one->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(held, NULL);
}

int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&other.spare, NULL, idle, NULL);
    serve(&task, &other);
    int seen = shared;
    join(&task.spare);
    join(&other.thread);
    join(&other.spare);
    return seen;
}
