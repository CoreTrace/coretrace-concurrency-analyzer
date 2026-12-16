// SPDX-License-Identifier: Apache-2.0
// Unit of main: the handle lies in the global holder, which any unit may name, and the thread
// calls notify, which another unit defines: only that unit tells whether notify writes holder, in
// which case it swaps the thread's handle and the spare's, and main's join ends the spare while
// the thread runs on. notify swaps them under the lock main creates the thread and reads the
// handles under, so neither handle races; the thread then signals, main waits for the signal
// before reading the handle, and ends the thread last, through the spare's handle (#241).
#include "task.h"

#include <stdatomic.h>
#include <stddef.h>

struct Task holder;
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
    pthread_create(&holder.spare, NULL, idle, NULL);
    pthread_mutex_lock(&handles); // the swap waits until pthread_create has stored the handle
    pthread_create(&holder.thread, NULL, writer, NULL);
    pthread_mutex_unlock(&handles);
    while (!atomic_exchange_explicit(&signalled, 0, memory_order_acquire))
    {
    }
    pthread_mutex_lock(&handles);
    pthread_t started = holder.thread;
    pthread_mutex_unlock(&handles);
    pthread_join(started, NULL);
    int seen = shared;
    pthread_mutex_lock(&handles);
    pthread_t spare = holder.spare;
    pthread_mutex_unlock(&handles);
    pthread_join(spare, NULL);
    return seen;
}
