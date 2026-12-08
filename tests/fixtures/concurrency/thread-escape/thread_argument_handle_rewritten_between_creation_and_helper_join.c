// SPDX-License-Identifier: Apache-2.0
// main points the handle at idle between the creation and the helper's join, writing the handle's
// own bytes: run, handed the task, outlives main's frame unjoined (#241). Expected: the frame
// escape, and a thread not joined.
#include <pthread.h>
#include <stddef.h>
struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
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
    task.thread = task.spare;
    stop(&task);
    return 0;
}
