// SPDX-License-Identifier: Apache-2.0
// The helper starts the thread into the handle of the task its first parameter points to and hands
// it the task the field of its second parameter, main's control block, points to. Its caller
// stores the address of a task of its frame through redirect, which another unit sets, then hands
// the helper that task and main's control block. Pointed at the control block, redirect makes the
// store set the field: the thread is handed the handle's task and swaps its handle and the
// spare's, under the lock every join reads them under, so neither handle races, and signals; the
// helper's first join ends the spare, its read of shared races with the thread, and its second
// join ends the thread. Pointed elsewhere, the thread swaps the handles of main's task, the first
// join ends the thread, the second the spare, and nothing races (#241).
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

static int start(struct Task* task, struct Ctl* ctl)
{
    pthread_mutex_lock(&handles); // the swap waits until both handles are stored
    pthread_create(&task->thread, NULL, rewriting, ctl->task);
    pthread_create(&task->spare, NULL, idle, NULL);
    pthread_mutex_unlock(&handles);
    while (!atomic_exchange_explicit(&swapped, 0, memory_order_acquire))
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

static int stage(struct Ctl* ctl)
{
    struct Task local = {0};
    redirect->task = &local;
    return start(&local, ctl);
}

int main(void)
{
    struct Task task = {0};
    control.task = &task;
    return stage(&control);
}
