// SPDX-License-Identifier: Apache-2.0
// main stores the task's address in a global a thread reads back while the helper's join has not
// waited, to point the handle at idle: run, handed the task, may outlive main's frame unjoined
// (#241). Expected: the frame escape, and a thread not joined.
#include <pthread.h>
#include <stddef.h>
struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};
static struct Task* published;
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
    (void)argument;
    struct Task* task = published;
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
    published = &task;
    pthread_create(&meddling, NULL, meddler, NULL);
    stop(&task);
    pthread_join(meddling, NULL);
    return 0;
}
