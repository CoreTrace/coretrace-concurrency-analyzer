// SPDX-License-Identifier: Apache-2.0
// main reads its static task's self field into a local before keeping the task's own address there,
// starts the writer, handed the task, into the handle reached through the field and joins the copy
// it takes through it. The writer copies the field into for_peer under the lock. main runs once:
// the local holds what the field held before, never the task's address, and is only compared with
// null, so the join waits for the writer before main reads shared (#241).
// Expected: nothing.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    struct Task* self;
    struct Task* for_peer;
};

static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static int shared;
static struct Task task;

static void* writer(void* argument)
{
    struct Task* task = argument;
    pthread_mutex_lock(&handles);
    task->for_peer = task->self;
    pthread_mutex_unlock(&handles);
    shared += 1;
    return NULL;
}

int main(void)
{
    struct Task* before = task.self;
    task.self = &task;
    pthread_create(&task.self->thread, NULL, writer, &task);
    pthread_mutex_lock(&handles);
    pthread_t first = task.self->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(first, NULL);
    return shared + (before != NULL);
}
