// SPDX-License-Identifier: Apache-2.0
// main starts idle into the handle its task's self field leads to at a label written before the
// writer's start, which it jumps back to once the writer runs: idle replaces the writer's handle,
// the join of the copy taken through the field waits for idle, and main reads shared while the
// writer may run. The writer is joined last, through a copy of its handle (#241).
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

int main(int argc, char** argv)
{
    (void)argv;
    struct Task task = {0};
    task.self = &task;
    pthread_t started = task.thread;
    if (argc > 0)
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
