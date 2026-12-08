// SPDX-License-Identifier: Apache-2.0
// The helper reads the task's address back from the task before its join and points the handle at
// idle through it: run, handed the task, outlives main's frame unjoined (#241). Expected: the frame
// escape, and a thread not joined.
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
    struct Task* alias = task->self;
    alias->thread = alias->spare;
    pthread_join(task->thread, NULL);
}
int main(void)
{
    struct Task task = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, run, &task);
    task.self = &task;
    stop(&task);
    return 0;
}
