// SPDX-License-Identifier: Apache-2.0
// Unit of main: the handle lies in the global holder, and the thread is handed the pointer the
// global registry holds, which another unit sets. This unit keeps no global's address: only that
// unit tells whether registry may designate holder, in which case the thread swaps its handle and
// the spare's, and main's join ends the spare while the thread runs on. The thread swaps them
// under the lock main reads them under, so neither handle races, and then signals; main waits
// for the signal before reading the handle, and ends the thread last, through the spare's handle
// (#241).
#include "task.h"

#include <stdatomic.h>
#include <stddef.h>

struct Task holder;
struct Task other;
struct Task* registry;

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

int main(void)
{
    pthread_create(&holder.spare, NULL, idle, NULL);
    publish();
    pthread_mutex_lock(&handles); // the swap waits until pthread_create has stored the handle
    pthread_create(&holder.thread, NULL, rewriting, registry);
    pthread_mutex_unlock(&handles);
    while (!atomic_exchange_explicit(&swapped, 0, memory_order_acquire))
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
