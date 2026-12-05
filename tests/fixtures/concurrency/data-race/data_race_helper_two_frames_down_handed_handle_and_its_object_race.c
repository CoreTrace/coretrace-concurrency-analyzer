// SPDX-License-Identifier: Apache-2.0
// The same, the handle and the object handed down through one more function (#241).
// Expected: main's read of shared after its join races with rewriting, and so does the join with
// rewriting's write of the handle.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};

static int shared;

/* Gives the spare handle a thread to name. */
static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

/* Installs the spare's handle in place of its own, then writes shared. */
static void* rewriting(void* argument)
{
    struct Task* task = argument;
    task->thread = task->spare;
    shared += 1;
    return NULL;
}

static void spawn_into(pthread_t* handle, void* (*entry)(void*), struct Task* argument)
{
    pthread_create(handle, NULL, entry, argument);
}

static void start(struct Task* task, void* (*entry)(void*))
{
    spawn_into(&task->thread, entry, task);
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    start(&task, rewriting);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(task.spare, NULL);
    return seen;
}
