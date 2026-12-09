// SPDX-License-Identifier: Apache-2.0
// main keeps the task's own address in its self field, starts the writer, handed the task, into the
// handle reached through the field and keeps a copy of that handle. It then starts idle into the
// same handle through the field, replacing the writer's, and joins the copy it takes through the
// field: that join waits for idle, and main reads shared while the writer may run. The writer is
// joined last, through the copy (#241).
// Expected: main's read of shared races with the writer, and nothing else.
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

int main(void)
{
    struct Task task = {0};
    task.self = &task;
    pthread_create(&task.self->thread, NULL, writer, &task);
    pthread_t started = task.thread;
    pthread_create(&task.self->thread, NULL, idle, NULL);
    pthread_mutex_lock(&handles);
    pthread_t first = task.self->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(first, NULL);
    int seen = shared;
    pthread_join(started, NULL);
    return seen;
}
