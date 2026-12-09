// SPDX-License-Identifier: Apache-2.0
// main starts idle into the handle reached through the task's self field while it holds another
// task's address, and the writer, handed the task, once the field holds the task's own; the
// writer copies the field into for_peer under the lock. A helper main calls copies the field
// into for_peer too, and main points the field at the other task through that copy before the
// join of the copy it takes through the field.
// That join waits for idle, the wrong thread, and main reads shared while the writer may run.
// The last join, back through the task's own address, ends the writer (#241).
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

static void keep_copy(struct Task* task)
{
    task->for_peer = task->self;
}

int main(void)
{
    struct Task task = {0};
    task.self = &other;
    pthread_create(&task.self->thread, NULL, idle, NULL);
    task.self = &task;
    pthread_create(&task.self->thread, NULL, writer, &task);
    pthread_mutex_lock(&handles);
    keep_copy(&task);
    task.for_peer->self = &other;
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
