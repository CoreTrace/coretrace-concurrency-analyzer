// SPDX-License-Identifier: Apache-2.0
// Unit of the helper: work starts a thread into the handle of its first parameter on its second,
// joins it, then reads shared. The thread installs the spare's handle in place of its own, under
// the lock work reads the handle under before joining: the handle itself does not race, but when
// a call hands work one object for both parameters, its join may wait for the spare. main hands
// it two objects; another unit calls work too, with what that unit passes (#241).
#include "task.h"

#include <stddef.h>

int shared;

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

int work(struct Task* task, struct Task* other)
{
    pthread_create(&task->thread, NULL, rewriting, other);
    pthread_mutex_lock(&handles);
    pthread_t started = task->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(started, NULL);
    return shared;
}

int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    int seen = work(&task, &other);
    pthread_join(task.spare, NULL);
    run_other();
    return seen;
}
