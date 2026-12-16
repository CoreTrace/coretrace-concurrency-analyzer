// SPDX-License-Identifier: Apache-2.0
// A helper joins the thread in another object's handle, then restarts it on the pointer it reads in
// the task: the joined thread pointed it at the task itself (#241). The thread swaps its handle and
// the spare's under the lock the creation and every read of the handles hold, then signals; the
// join waits for the signal before reading the handle. Expected: the race between the read of
// shared after the join and rewriting's write of it, and nothing else.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
    struct Task* self;
};
struct Holder
{
    int tag;
    pthread_t thread;
};

static int shared;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static atomic_int swapped;

/* Gives the spare handle a thread to name. */
static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

/* Points the task it is handed at itself. */
static void* run(void* argument)
{
    struct Task* task = argument;
    task->self = task;
    return NULL;
}

/* Swaps its handle and the spare's under the lock, signals, then writes shared. */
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

static void restart(struct Task* task, struct Holder* holder)
{
    pthread_join(holder->thread, NULL);
    pthread_mutex_lock(&handles); // the swap waits until pthread_create has stored the handle
    pthread_create(&task->thread, NULL, rewriting, task->self);
    pthread_mutex_unlock(&handles);
}

int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    struct Holder holder = {0};
    task.self = &other;
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&holder.thread, NULL, run, &task);
    restart(&task, &holder);
    while (!atomic_exchange_explicit(&swapped, 0, memory_order_acquire))
    {
    }
    {
        pthread_mutex_lock(&handles);
        pthread_t joined = task.thread;
        pthread_mutex_unlock(&handles);
        pthread_join(joined, NULL);
    }
    int seen = shared;
    {
        pthread_mutex_lock(&handles);
        pthread_t spare = task.spare;
        pthread_mutex_unlock(&handles);
        pthread_join(spare, NULL);
    }
    return seen;
}
