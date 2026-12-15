// SPDX-License-Identifier: Apache-2.0
// The handle lies in an object a global pointer designates, and the thread is handed nothing
// (#241).
// Expected: no race: main's join waits for counting.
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

/* Writes nothing through its argument. */
static void* counting(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

int main(void)
{
    static struct Task task;
    registry = &task;
    pthread_create(&registry->spare, NULL, idle, NULL);
    pthread_create(&registry->thread, NULL, counting, NULL);
    pthread_join(registry->thread, NULL);
    int seen = shared;
    pthread_join(registry->spare, NULL);
    return seen;
}
