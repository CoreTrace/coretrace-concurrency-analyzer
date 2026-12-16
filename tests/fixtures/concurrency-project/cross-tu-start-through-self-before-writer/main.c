// SPDX-License-Identifier: Apache-2.0
// main starts idle into the handle its task's self field leads to while the field holds another
// task's address, then keeps the task's own address there, starts the writer, handed the task, into
// the handle reached through the field and joins the copy it takes through it. The writer copies
// the field into for_peer under the lock. idle's start is done before the writer starts, so it
// cannot replace the writer's handle: the join waits for the writer before main reads shared (#241).
// Expected: nothing, analysed alone or with report.c in a project.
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
    task.self = &other;
    pthread_create(&task.self->thread, NULL, idle, NULL);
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
