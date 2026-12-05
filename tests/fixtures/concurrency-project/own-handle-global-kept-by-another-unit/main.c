// SPDX-License-Identifier: Apache-2.0
// Unit of main: the handle lies in the global holder, and the thread is handed the pointer the
// global registry holds, which another unit sets. This unit keeps no global's address: only that
// unit tells whether registry may designate holder, in which case the thread installs the spare's
// handle in place of its own and main's join may wait for the spare. The thread replaces the
// handle under the lock main reads it under before joining, so the handle itself does not race
// (#241).
#include "task.h"

#include <stddef.h>

struct Task holder;
struct Task other;
struct Task* registry;

static int shared;

static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;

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
    pthread_mutex_unlock(&handles);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&holder.spare, NULL, idle, NULL);
    publish();
    pthread_create(&holder.thread, NULL, rewriting, registry);
    pthread_mutex_lock(&handles);
    pthread_t started = holder.thread;
    pthread_mutex_unlock(&handles);
    pthread_join(started, NULL);
    int seen = shared;
    pthread_join(holder.spare, NULL);
    return seen;
}
