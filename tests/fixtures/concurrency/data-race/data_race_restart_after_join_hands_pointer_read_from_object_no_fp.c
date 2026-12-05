// SPDX-License-Identifier: Apache-2.0
// restart joins the thread in its task's handle, then starts rewriting on the pointer it reads
// in the task: main left there the address of another task, and the joined thread writes
// nothing, so rewriting writes that other task's handle, never the one main joins (#241).
// Expected: no race: main's join waits for rewriting.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
    struct Task* self;
};

static int shared;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}
static void* run(void* argument)
{
    (void)argument;
    return NULL;
}
static void* rewriting(void* argument)
{
    struct Task* task = argument;
    task->thread = task->spare;
    shared += 1;
    return NULL;
}

static void restart(struct Task* task)
{
    pthread_join(task->thread, NULL);
    pthread_create(&task->thread, NULL, rewriting, task->self);
}

int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    task.self = &other;
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, run, &task);
    restart(&task);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(task.spare, NULL);
    return seen;
}
