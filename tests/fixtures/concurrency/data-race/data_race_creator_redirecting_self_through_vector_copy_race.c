// SPDX-License-Identifier: Apache-2.0
// main starts idle into the handle reached through the task's self field while it holds another
// task's address, and the writer, handed the task, once the field holds the task's own; the
// writer copies the field into for_peer under the lock. main reads the self and for_peer
// fields together as one vector of two words and hands it by value to a helper, which takes the
// task's address back out of it and points the field at the other task, before the join of the
// copy main takes through the field.
// That join waits for idle, the wrong thread, and main reads shared while the writer may run.
// The last join, back through the task's own address, ends the writer (#241).
// Expected: main's read of shared races with the writer, and nothing else.
#include <pthread.h>
#include <stddef.h>
#include <string.h>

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

typedef long Words __attribute__((vector_size(16), may_alias, aligned(8)));

static void redirect_from(Words words)
{
    struct Task* task;
    memcpy(&task, &words, sizeof task);
    task->self = &other;
}

int main(void)
{
    struct Task task = {0};
    task.self = &other;
    pthread_create(&task.self->thread, NULL, idle, NULL);
    task.self = &task;
    pthread_create(&task.self->thread, NULL, writer, &task);
    pthread_mutex_lock(&handles);
    redirect_from(*(Words*)&task.self);
    pthread_t first = task.self->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(first, NULL);
    int seen = shared;
    pthread_mutex_lock(&handles);
    task.self = &task;
    pthread_t second = task.self->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(second, NULL);
    return seen;
}
