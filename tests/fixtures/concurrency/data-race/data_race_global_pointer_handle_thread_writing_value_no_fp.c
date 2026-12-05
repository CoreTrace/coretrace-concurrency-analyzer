// SPDX-License-Identifier: Apache-2.0
// The handle lies in an object a global pointer designates, and the thread is handed that
// pointer but writes another field of the object (#241).
// Expected: no race: main's join waits for valuing.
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

/* Writes the task's value, not its handle, then shared. */
static void* valuing(void* argument)
{
    struct Task* task = argument;
    task->value = 1;
    shared += 1;
    return NULL;
}

int main(void)
{
    registry = malloc(sizeof *registry);
    if (registry == NULL)
        return 1;
    pthread_create(&registry->spare, NULL, idle, NULL);
    pthread_create(&registry->thread, NULL, valuing, registry);
    pthread_join(registry->thread, NULL);
    int seen = shared;
    pthread_join(registry->spare, NULL);
    return seen;
}
