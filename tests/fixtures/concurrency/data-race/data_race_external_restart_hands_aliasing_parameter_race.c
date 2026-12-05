// SPDX-License-Identifier: Apache-2.0
// The helper of the first fixture has external linkage: analysed alone, the unit takes its
// calls for all of them, and main's call passes the same object for both parameters (#241).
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

/* The first thread in the handle. */
static void* run(void* argument)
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

void restart(struct Task* task, struct Task* other)
{
    pthread_join(task->thread, NULL);
    pthread_create(&task->thread, NULL, rewriting, other);
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, run, &task);
    restart(&task, &task);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(task.spare, NULL);
    return seen;
}
