// SPDX-License-Identifier: Apache-2.0
// The helper stores the address of a task of its frame through redirect, which another unit sets,
// then starts the thread into the handle of the task the field of its parameter, main's control
// block, points to, and hands it its own task. Pointed at the control block, redirect makes the
// store set that field: the handle lies in the helper's task, whose handles the thread swaps,
// under the lock every join reads them under, so neither handle races, and signals; the helper's
// first join ends the spare, its read of shared races with the thread, and its second join ends
// the thread. Pointed elsewhere, the handle lies in main's task, the first join ends the thread,
// the second the spare, and nothing races (#241).
#include "ctl.h"

#include <stdatomic.h>
#include <stddef.h>

struct Ctl control;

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

static int start(struct Ctl* ctl)
{
    struct Task local = {0};
    redirect->task = &local;
    pthread_mutex_lock(&handles); // the swap waits until both handles are stored
    pthread_create(&ctl->task->thread, NULL, rewriting, &local);
    pthread_create(&ctl->task->spare, NULL, idle, NULL);
    pthread_mutex_unlock(&handles);
    while (!atomic_exchange_explicit(&swapped, 0, memory_order_acquire))
    {
    }
    pthread_mutex_lock(&handles);
    pthread_t started = ctl->task->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(started, NULL);
    int seen = shared;
    pthread_mutex_lock(&handles);
    pthread_t spare = ctl->task->spare;
    pthread_mutex_unlock(&handles);
    pthread_join(spare, NULL);
    return seen;
}

int main(void)
{
    struct Task task = {0};
    control.task = &task;
    return start(&control);
}
