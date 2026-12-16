// SPDX-License-Identifier: Apache-2.0
// run, called twice by main, reads its static task's self field into a local before keeping the
// task's own address there, starts the writer, handed the task, into the handle reached through the
// field, joins the copy it takes through it under the lock and reads shared; on its second run it
// also joins idle. The writer copies the field into for_peer under the lock. On the second run the
// local holds the address the first run kept, but run only compares it with null: the field holds
// the task's own address at every read, and each join waits for its writer before run reads shared
// (#241).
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

static struct Task other;
static pthread_mutex_t handles = PTHREAD_MUTEX_INITIALIZER;
static int shared;
static struct Task task;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    struct Task* task = argument;
    pthread_mutex_lock(&handles);
    task->for_peer = task->self;
    pthread_mutex_unlock(&handles);
    shared += 1;
    return NULL;
}

static int run(void)
{
    struct Task* previous = task.self;
    task.self = &task;
    pthread_create(&task.self->thread, NULL, writer, &task);
    pthread_mutex_lock(&handles);
    pthread_t first = task.self->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(first, NULL);
    int seen = shared;
    if (previous != NULL)
        pthread_join(other.thread, NULL);
    return seen;
}

int main(void)
{
    pthread_create(&other.thread, NULL, idle, NULL);
    int seen = run();
    return seen + run();
}
