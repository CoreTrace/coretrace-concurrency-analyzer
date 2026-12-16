// SPDX-License-Identifier: Apache-2.0
// main starts the thread into the handle of the holder the owner field of the task leads to. The
// thread copies that pointer into for_peer, another field of the task; nothing replaces the
// handle, and main joins it through the same field before reading shared (#241).
// Expected: nothing.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

struct Holder
{
    pthread_t thread;
};

struct Task
{
    int value;
    struct Holder* owner;
    struct Holder* for_peer;
};

static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void* writer(void* argument)
{
    struct Task* task = argument;
    pthread_mutex_lock(&handles);
    task->for_peer = task->owner;
    pthread_mutex_unlock(&handles);
    shared += 1;
    return NULL;
}

int main(void)
{
    struct Holder holder;
    struct Task task = {0};
    task.owner = &holder;
    pthread_create(&task.owner->thread, NULL, writer, &task);
    pthread_mutex_lock(&handles);
    pthread_t first = task.owner->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(first, NULL);
    return shared;
}
