// SPDX-License-Identifier: Apache-2.0
// The handle lies in an object a global pointer designates, and the thread is handed that
// pointer, read again from the global: both reads give one object, which the thread may
// replace its own handle in (#241).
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
static struct Task* registry;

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
    static struct Task task;
    registry = &task;
    pthread_create(&registry->spare, NULL, idle, NULL);
    pthread_create(&registry->thread, NULL, rewriting, registry);
    pthread_join(registry->thread, NULL);
    int seen = shared;
    pthread_join(registry->spare, NULL);
    return seen;
}
