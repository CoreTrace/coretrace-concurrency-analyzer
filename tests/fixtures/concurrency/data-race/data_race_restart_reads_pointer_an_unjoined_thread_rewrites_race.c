// SPDX-License-Identifier: Apache-2.0
// restart joins the thread in its task's handle, then starts rewriting on the pointer it reads
// in the task, which a thread restart does not join may point at the task itself meanwhile
// (#241).
// Expected: restart's read of the pointer races with meddler's write of it; main's join races
// with rewriting's write of the handle, and main's read of shared with rewriting's write of it.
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
static void* meddler(void* argument)
{
    struct Task* task = argument;
    task->self = task;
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
    pthread_t meddling;
    pthread_create(&meddling, NULL, meddler, &task);
    restart(&task);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(task.spare, NULL);
    pthread_join(meddling, NULL);
    return seen;
}
