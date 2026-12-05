// SPDX-License-Identifier: Apache-2.0
// The handle lies in a global, and the thread is handed an object allocated on the heap, which
// the thread rewrites the handle of (#241).
// Expected: no race: main's join waits for rewriting.
#include <pthread.h>
#include <stddef.h>
#include <stdlib.h>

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

int main(void)
{
    struct Task* heap = calloc(1, sizeof *heap);
    if (heap == NULL)
        return 1;
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, rewriting, heap);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(task.spare, NULL);
    free(heap);
    return seen;
}
