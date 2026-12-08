// SPDX-License-Identifier: Apache-2.0
// A thread started between the creation and the helper's join is handed the task and writes its
// value only: the bytes it writes miss the handle, so the helper's join ends run before main
// returns (#241). Expected: nothing.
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
    task->value = 1;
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
    pthread_join(task.spare, NULL);
    return 0;
}
