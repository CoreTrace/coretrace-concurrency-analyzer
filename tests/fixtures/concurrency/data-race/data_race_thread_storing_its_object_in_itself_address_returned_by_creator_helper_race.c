// SPDX-License-Identifier: Apache-2.0
// A thread stores the pointer it is handed in a field of the object it designates, then waits while
// another thread swaps its handle with the spare's, through a global main fills with the address a
// helper hands back. Main's first join then waits for the spare while the thread still runs. The
// object is then reached from the global, so the copy hands it on.
// Expected: one data race, main's read of shared between its two joins against writer.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <string.h>

struct Task
{
    int value;
    pthread_t thread;
    struct Task* self;
};

static struct Task* kept;

static struct Task* same(struct Task* task)
{
    return task;
}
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
    task->self = task;
    atomic_store_explicit(&published, 1, memory_order_release);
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

static void* peer(void* argument)
{
    (void)argument;
    while (!atomic_load_explicit(&published, memory_order_acquire))
    {
    }
    swap(kept);
    atomic_store_explicit(&changed, 1, memory_order_release);
    return NULL;
}

int main(void)
{
    struct Task task = {0};
    kept = same(&task);
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_t other;
    pthread_create(&other, NULL, peer, NULL);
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
