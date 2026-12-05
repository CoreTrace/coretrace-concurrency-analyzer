// SPDX-License-Identifier: Apache-2.0
// A helper starts a thread into the handle of the object it is handed, on a global; main hands
// it that global, so the thread may replace its own handle (#241).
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
static struct Task task;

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

static void start(struct Task* object)
{
    pthread_create(&object->thread, NULL, rewriting, &task);
}

int main(void)
{
    pthread_create(&task.spare, NULL, idle, NULL);
    start(&task);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(task.spare, NULL);
    return seen;
}
