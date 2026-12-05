// SPDX-License-Identifier: Apache-2.0
// restart joins the thread in another object's handle, then starts rewriting on the pointer it
// reads in the task: the joined thread pointed it at the task itself, so rewriting installs the
// spare's handle in place of its own (#241).
// Expected: main's join races with rewriting's write of the handle, and main's read of shared
// with rewriting's write of it, the join waiting for the spare.
#include <pthread.h>
#include <stddef.h>
struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
    struct Task* self;
};
struct Holder
{
    int tag;
    pthread_t thread;
};
static int shared;
static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}
static void* run(void* argument)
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
static void restart(struct Task* task, struct Holder* holder)
{
    pthread_join(holder->thread, NULL);
    pthread_create(&task->thread, NULL, rewriting, task->self);
}
int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    struct Holder holder = {0};
    task.self = &other;
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&holder.thread, NULL, run, &task);
    restart(&task, &holder);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(task.spare, NULL);
    return seen;
}
