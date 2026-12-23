// SPDX-License-Identifier: Apache-2.0
// serve writes the handle the self field of its task leads to, or starts a writer into the handle
// of the task. The writer, handed the task, copies its self field into for_peer, then raises shared
// under a lock. main calls serve once: the write, before the start and in no later run, cannot
// replace the writer's handle, and the join waits for the writer before main reads shared (#241,
// #267).
// Expected: no data race. One missing join, idle's, which no join names.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    struct Task* self;
    struct Task* for_peer;
};

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int shared;
static pthread_t spare;
static struct Task first;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    struct Task* task = argument;
    task->for_peer = task->self;
    pthread_mutex_lock(&lock);
    shared += 1;
    pthread_mutex_unlock(&lock);
    return NULL;
}

static void serve(struct Task* task, int start)
{
    if (!start)
        task->self->thread = spare;
    if (start)
        pthread_create(&task->thread, NULL, writer, task);
}

int main(void)
{
    first.self = &first;
    pthread_create(&spare, NULL, idle, NULL);
    serve(&first, 1);
    pthread_join(first.thread, NULL);
    return shared;
}
