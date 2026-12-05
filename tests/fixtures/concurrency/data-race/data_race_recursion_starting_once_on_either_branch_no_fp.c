// SPDX-License-Identifier: Apache-2.0
// restart either recurses or joins its task's thread and starts rewriting on the other task,
// never both: each run of it fills the handle once, on one branch or the other. The thread
// rewrites the other task's handle, never the one main joins.
// Expected: no race: main's join waits for rewriting.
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

/* The first thread in the task's handle: it writes nothing. */
static void* run(void* argument)
{
    (void)argument;
    return NULL;
}

/* Installs its task's spare handle in place of that task's own, then writes shared. */
static void* rewriting(void* argument)
{
    struct Task* task = argument;
    task->thread = task->spare;
    shared += 1;
    return NULL;
}

static void restart(struct Task* task, struct Task* other, int depth)
{
    if (depth > 0)
    {
        restart(task, other, depth - 1);
        return;
    }
    pthread_join(task->thread, NULL);
    pthread_create(&task->thread, NULL, rewriting, other);
}

int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, run, &task);
    restart(&task, &other, 1);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(task.spare, NULL);
    return seen;
}
