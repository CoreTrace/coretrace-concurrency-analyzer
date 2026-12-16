// SPDX-License-Identifier: Apache-2.0
// run is handed main's local task, and a helper joins the handle in it before main returns. The
// helper returns the spare's identifier, a pointer where pthread_t is one, which main compares and
// joins: no function handed the task stores or returns its address, so that value cannot be it,
// and the helper's join stands (#241).
// Expected: nothing.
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

static pthread_t stop(struct Task* task)
{
    pthread_join(task->thread, NULL);
    return task->spare;
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, run, &task);
    pthread_t spare = stop(&task);
    task.value = pthread_equal(spare, task.spare);
    pthread_join(spare, NULL);
    return task.value;
}
