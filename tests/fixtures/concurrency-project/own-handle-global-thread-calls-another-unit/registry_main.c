// SPDX-License-Identifier: Apache-2.0
// Another unit of main: the task lies where the global registry points, which another unit sets,
// and the thread calls notify, which that unit defines: only that unit tells whether notify writes
// the task registry designates, in which case it swaps the thread's handle and the spare's, and
// main's join ends the spare while the thread runs on. notify swaps them under the lock main
// creates the thread and reads the handles under, so neither handle races; the thread then
// signals, main waits for the signal before reading the handle, and ends the thread last, through
// the spare's handle (#241).
#include "task.h"

#include <stdatomic.h>
#include <stddef.h>

pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;

static int shared;
static atomic_int signalled;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    (void)argument;
    notify();
    atomic_store_explicit(&signalled, 1, memory_order_release);
    shared += 1;
    return NULL;
}

int main(void)
{
    struct Task* task = registry;
    pthread_create(&task->spare, NULL, idle, NULL);
    pthread_mutex_lock(&handles); // the swap waits until pthread_create has stored the handle
    pthread_create(&task->thread, NULL, writer, NULL);
    pthread_mutex_unlock(&handles);
    while (!atomic_exchange_explicit(&signalled, 0, memory_order_acquire))
    {
    }
    pthread_mutex_lock(&handles);
    pthread_t started = task->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(started, NULL);
    int seen = shared;
    pthread_mutex_lock(&handles);
    pthread_t spare = task->spare;
    pthread_mutex_unlock(&handles);
    pthread_join(spare, NULL);
    return seen;
}
