// SPDX-License-Identifier: Apache-2.0
// The handle's address is formed from a global pointer, then a call may change the global
// before the thread is handed what it holds: the two reads may give two objects or one (#241).
// Expected: main's read of shared after its join races with rewriting, and so does the join with
// rewriting's write of the handle.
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

static void touch(void)
{
    shared += 0;
}

int main(void)
{
    registry = malloc(sizeof *registry);
    if (registry == NULL)
        return 1;
    pthread_create(&registry->spare, NULL, idle, NULL);
    pthread_t* handle = &registry->thread;
    touch();
    pthread_create(handle, NULL, rewriting, registry);
    pthread_join(registry->thread, NULL);
    int seen = shared;
    pthread_join(registry->spare, NULL);
    return seen;
}
