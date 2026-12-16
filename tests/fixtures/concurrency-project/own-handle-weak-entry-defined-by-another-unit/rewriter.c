// SPDX-License-Identifier: Apache-2.0
// The definition of the thread entry that replaces the weak one of the fixture
// data_race_locked_weak_thread_entry_may_be_replaced_race.c: it swaps the handle of the task it is
// handed and the spare's under the lock, then signals (#241).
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

extern int shared;
extern pthread_mutex_t handles;
extern atomic_int swapped;

void* rewriting(void* argument)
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
