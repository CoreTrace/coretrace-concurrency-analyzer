// SPDX-License-Identifier: Apache-2.0
// The peer field of the task leads to a peer whose owner field leads to the holder of the thread's
// handle, and no pointer leads to the task. The thread copies the peer pointer into for_peer,
// another field of the task, under the lock a helper reads it under, then waits while main hands
// the owner field of the peer the copy leads to another helper, which swaps the thread's handle
// with the spare's by assignments through it: main's first join waits for the spare while the
// thread runs on, and main reads shared before joining the thread (#241).
// Expected: main's read of shared between its two joins races with writer.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

struct Holder
{
    int value;
    pthread_t thread;
};

struct Peer
{
    int value;
    struct Holder* owner;
};

struct Task
{
    int value;
    struct Peer* peer;
    struct Peer* for_peer;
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
    task->for_peer = task->peer;
    pthread_mutex_unlock(&copies);
    while (!atomic_load_explicit(&changed, memory_order_acquire))
    {
    }
    shared += 1;
    return NULL;
}

/* Swaps the handle of the holder it is handed with the spare's. The caller holds handles. */
static void assign_handles(struct Holder* holder)
{
    pthread_t moved = holder->thread;
    holder->thread = spare;
    spare = moved;
}

/* Waits for the copy the thread leaves in the task, and returns it. */
static struct Peer* published(struct Task* task)
{
    struct Peer* copy = NULL;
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
    struct Holder holder = {0};
    struct Peer peer = {.owner = &holder};
    struct Task task = {.peer = &peer};
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&holder.thread, NULL, writer, &task);
    struct Peer* copy = published(&task);
    pthread_mutex_lock(&handles);
    assign_handles(copy->owner);
    pthread_mutex_unlock(&handles);
    atomic_store_explicit(&changed, 1, memory_order_release);
    pthread_mutex_lock(&handles);
    pthread_t first = holder.thread;
    pthread_mutex_unlock(&handles);
    pthread_join(first, NULL);
    int seen = shared;
    pthread_mutex_lock(&handles);
    pthread_t second = spare;
    pthread_mutex_unlock(&handles);
    pthread_join(second, NULL);
    return seen;
}
