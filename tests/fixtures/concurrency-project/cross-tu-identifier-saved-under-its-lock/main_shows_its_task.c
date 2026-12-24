// SPDX-License-Identifier: Apache-2.0
// start returns the identifier of the writer, read under the lock before the writer may replace it,
// and main joins it. main first hands its task to watch, of another unit, whose thread puts the
// identifier of idle in the handle without the lock: read past that, the identifier start returns is
// idle's, and the writer still runs when main reads shared (#241, #267).
#include "task.h"

#include <stddef.h>

static int shared;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    struct Task* task = argument;
    pthread_mutex_lock(&handles);
    task->thread = task->spare;
    pthread_mutex_unlock(&handles);
    shared += 1;
    return NULL;
}

static pthread_t start(struct Task* task)
{
    pthread_mutex_lock(&handles);
    pthread_create(&task->thread, NULL, writer, task);
    pthread_t started = task->thread;
    pthread_mutex_unlock(&handles);
    return started;
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    watch(&task);
    pthread_join(start(&task), NULL);
    return shared;
}
