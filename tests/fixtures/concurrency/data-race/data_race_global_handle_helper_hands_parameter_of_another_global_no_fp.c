// SPDX-License-Identifier: Apache-2.0
// A helper starts a thread into the handle of one global, on the object it is handed; main
// hands it another global (#241).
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
static struct Task task;
static struct Task other;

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
    pthread_create(&task.thread, NULL, rewriting, object);
}

int main(void)
{
    pthread_create(&task.spare, NULL, idle, NULL);
    start(&other);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(task.spare, NULL);
    return seen;
}
