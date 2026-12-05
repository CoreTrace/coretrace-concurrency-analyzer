// SPDX-License-Identifier: Apache-2.0
// A helper the thread calls stores the pointer it is handed in a field of the object it
// designates, and another helper joins the thread, then reads that field. The store hands the
// object to no one: the join ends the only thread writing it.
// Expected: no diagnostic.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    struct Task* self;
};

static int seen;

static void link(struct Task* task)
{
    task->self = task;
}

static void* run(void* argument)
{
    struct Task* task = argument;
    link(task);
    task->value += 1;
    return NULL;
}

static void finish(struct Task* task)
{
    pthread_join(task->thread, NULL);
    seen = task->self == task && task->value == 1;
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.thread, NULL, run, &task);
    finish(&task);
    return seen;
}
