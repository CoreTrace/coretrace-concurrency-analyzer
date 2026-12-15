// SPDX-License-Identifier: Apache-2.0
// A thread handed the task stores the task's address in it, then reads it back and points the
// handle at idle through it, while the helper's join may not have waited: run may outlive main's
// frame unjoined (#241). Expected: the frame escape, and a thread not joined.
#include <pthread.h>
#include <stddef.h>
struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
    struct Task* self;
};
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
    struct Task* alias = task->self;
    alias->thread = alias->spare;
    return NULL;
}
static void stop(struct Task* task)
{
    pthread_join(task->thread, NULL);
}
int main(void)
{
    struct Task task = {0};
    pthread_t meddling;
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, run, &task);
    pthread_create(&meddling, NULL, meddler, &task);
    stop(&task);
    pthread_join(meddling, NULL);
    return 0;
}
