// SPDX-License-Identifier: Apache-2.0
// main leaves the task's address in its self field. The thread copies that pointer into for_peer,
// another field of the task, under the lock a helper reads it under. main only reads the task's
// value through the copy the helper returns, itself and through another helper, compares where it
// keeps that copy with the place a global names, and swaps nothing: main's first join ends the
// thread before main reads shared (#241).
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
static pthread_mutex_t copies = PTHREAD_MUTEX_INITIALIZER;
static atomic_int changed;
static int shared;
/* Where a copy is watched, if anywhere. */
static struct Task** watched;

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

/* Reads the value of the task it is handed. */
static int peek(const struct Task* task)
{
    return task->value;
}

/* Waits for the copy the thread leaves in the task, and returns it. */
static struct Task* published(struct Task* task)
{
    struct Task* copy = NULL;
    while (copy == NULL)
    {
        pthread_mutex_lock(&copies);
        copy = task->for_peer;
        pthread_mutex_unlock(&copies);
    }
    return copy;
}

int main(void)
{
    struct Task task = {0};
    task.self = &task;
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, &task);
    struct Task* copy = published(&task);
    int value = (&copy != watched ? copy->value : 0) + peek(copy);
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
    return seen + value;
}
