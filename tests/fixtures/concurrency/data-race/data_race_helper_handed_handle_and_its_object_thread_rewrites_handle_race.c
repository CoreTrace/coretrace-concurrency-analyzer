// SPDX-License-Identifier: Apache-2.0
// A helper is handed a handle and an object apart, and starts its thread into the one on the
// other; main hands it the handle of the object it hands, so the thread may replace its own
// handle (#241).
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

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    spawn_into(&task.thread, rewriting, &task);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(task.spare, NULL);
    return seen;
}
