// SPDX-License-Identifier: Apache-2.0
// main jumps straight to the writer's start, written below a label where it starts idle into the
// handle its task's self field leads to, and jumps back to that label once the writer runs: idle
// replaces the writer's handle, the join of the copy taken through the field waits for idle, and
// main reads shared while the writer may run. Every path to the joins goes through the writer's
// start; the writer is joined last, through a copy of its handle (#241).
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
    pthread_t started;
    task.self = &task;
    goto start;
replace:
    pthread_create(&task.self->thread, NULL, idle, NULL);
    goto join;
start:
    pthread_create(&task.self->thread, NULL, writer, &task);
    started = task.thread;
    goto replace;
join:
    pthread_mutex_lock(&handles);
    pthread_t first = task.self->thread;
    pthread_mutex_unlock(&handles);
    pthread_join(first, NULL);
    int seen = shared;
    pthread_join(started, NULL);
    return seen;
}
