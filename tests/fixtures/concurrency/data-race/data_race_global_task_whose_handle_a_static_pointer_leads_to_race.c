// SPDX-License-Identifier: Apache-2.0
// A static pointer leads to a field of the task, from which the writer goes back to the task and
// puts another identifier in the handle: main's join may wait for another thread while the writer
// still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
    pthread_t starter;
};

static int shared;
static struct Task task;
static int* counted;

static void* writer(void* argument)
{
    (void)argument;
    struct Task* owner = (struct Task*)((char*)counted - offsetof(struct Task, count));
    owner->thread = owner->starter;
    shared += 1;
    return NULL;
}

int main(void)
{
    counted = &task.count;
    task.starter = pthread_self();
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
