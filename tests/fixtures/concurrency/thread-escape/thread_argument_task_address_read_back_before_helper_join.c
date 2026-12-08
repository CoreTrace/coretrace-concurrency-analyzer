// SPDX-License-Identifier: Apache-2.0
// main stores the task's address in the task, reads it back before the helper's join and points the
// handle at idle through it: the join waits for idle, and run, handed the task, outlives main's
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
static void stop(struct Task* task)
{
    pthread_join(task->thread, NULL);
}
int main(void)
{
    struct Task task = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, run, &task);
    task.self = &task;
    struct Task* alias = task.self;
    alias->thread = alias->spare;
    stop(&task);
    return 0;
}
