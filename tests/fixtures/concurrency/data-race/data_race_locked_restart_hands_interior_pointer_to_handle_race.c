// SPDX-License-Identifier: Apache-2.0
// The task holds its two handles in an array, the thread's first and the spare's second. The helper
// hands its new thread a pointer to the first element, the handle itself inside the object: the
// thread swaps the two handles through it, under the lock the creation and every read of the
// handles take, then signals; main's join waits for the signal and ends the spare, and the final
// join of the spare's handle ends the thread (#241).
// Expected: main's read of shared after its join races with replacing, and nothing else.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t handles[2];
};

static int shared;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static atomic_int swapped;

/* Gives the spare handle a thread to name. */
static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

/* The first thread in the handle. */
static void* run(void* argument)
{
    (void)argument;
    return NULL;
}

/* Swaps, through the pointer to its own handle and under the lock, its handle and the spare's,
   then signals. */
static void* replacing(void* argument)
{
    pthread_t* handle = argument;
    pthread_mutex_lock(&lock);
    handle[0] = handle[1];
    handle[1] = pthread_self();
    pthread_mutex_unlock(&lock);
    atomic_store_explicit(&swapped, 1, memory_order_release);
    shared += 1;
    return NULL;
}

static void restart(struct Task* task, pthread_t* slot)
{
    pthread_join(task->handles[0], NULL);
    pthread_mutex_lock(&lock); // the swap waits until pthread_create has stored the handle
    pthread_create(&task->handles[0], NULL, replacing, slot);
    pthread_mutex_unlock(&lock);
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.handles[1], NULL, idle, NULL);
    pthread_create(&task.handles[0], NULL, run, &task);
    restart(&task, &task.handles[0]);
    while (!atomic_exchange_explicit(&swapped, 0, memory_order_acquire))
    {
    }
    {
        pthread_mutex_lock(&lock);
        pthread_t joined = task.handles[0];
        pthread_mutex_unlock(&lock);
        pthread_join(joined, NULL);
    }
    int seen = shared;
    {
        pthread_mutex_lock(&lock);
        pthread_t spare = task.handles[1];
        pthread_mutex_unlock(&lock);
        pthread_join(spare, NULL);
    }
    return seen;
}
