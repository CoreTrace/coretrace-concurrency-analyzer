// SPDX-License-Identifier: Apache-2.0
// The thread is handed the task holding its handle and bumps its value through a helper calling
// itself on the task, which writes no handle: the join of the handle ends the thread.
// Expected: nothing.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
};

static int shared;

static void bump(struct Task* task, int depth)
{
    if (depth > 0)
    {
        bump(task, depth - 1);
        return;
    }
    task->value += 1;
}

static void* writer(void* argument)
{
    bump(argument, 2);
    shared += 1;
    return NULL;
}

int main(void)
{
    static struct Task task;
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared + task.value;
}
