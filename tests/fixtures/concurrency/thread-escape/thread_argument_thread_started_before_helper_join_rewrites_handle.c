// SPDX-License-Identifier: Apache-2.0
// A thread started between the creation and the helper's join is handed the task and points its
// handle at idle: run, handed the task, may outlive main's frame unjoined (#241). Expected: the
// frame escape, the helper's join racing with that write, and a thread not joined.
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
static void* meddler(void* argument)
{
    struct Task* task = argument;
    task->thread = task->spare;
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
