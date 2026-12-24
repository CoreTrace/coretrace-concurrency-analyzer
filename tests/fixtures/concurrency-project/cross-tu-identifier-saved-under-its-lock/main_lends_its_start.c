// SPDX-License-Identifier: Apache-2.0
// start returns the identifier of the writer, read under the lock before the writer may replace it,
// and main joins it. Another unit calls start too, on a task whose handle its own thread writes
// without the lock: what start returns there may name that other thread, the join may not wait for
// the writer, and main's read of shared races with it (#241, #267).
#include "task.h"

#include <stddef.h>

void use_start(void);

static int shared;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;

static void* writer(void* argument)
{
    struct Task* task = argument;
    pthread_mutex_lock(&handles);
    task->thread = task->spare;
    pthread_mutex_unlock(&handles);
    shared += 1;
    return NULL;
}

pthread_t start(struct Task* task)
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
    pthread_join(start(&task), NULL);
    use_start();
    return shared;
}
