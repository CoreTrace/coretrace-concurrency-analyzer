// SPDX-License-Identifier: Apache-2.0
// main starts idle, whose entry idle.c defines and which writes nothing, into another task's
// handle, keeps the task's own address in its self field, starts the writer, handed the task, into
// the handle reached through the field and joins the copy it takes through it. The writer copies
// the field into for_peer: the join waits for the writer before main reads shared, since what
// idle.c tells of idle shows it writes no handle (#241).
// Expected: nothing, in a project with idle.c.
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

void* idle(void* argument);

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
    pthread_create(&other.thread, NULL, idle, NULL);
    task.self = &task;
    pthread_create(&task.self->thread, NULL, writer, &task);
    pthread_mutex_lock(&handles);
    pthread_t first = task.self->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(first, NULL);
    int seen = shared;
    pthread_join(other.thread, NULL);
    return seen;
}
