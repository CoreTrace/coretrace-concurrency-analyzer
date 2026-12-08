// SPDX-License-Identifier: Apache-2.0
// The handle's address is formed from a global pointer, then a call may change the global before
// the thread is handed what it holds: the two reads may give two objects or one (#241). The thread
// installs the spare's handle in place of its own under the gate the creation and the copy of its
// identifier are made under; the join waits for that copy, then shared is read. Expected: the race
// between the read of the handle without the gate and rewriting's write of it, and nothing else.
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
static pthread_mutex_t gate = PTHREAD_MUTEX_INITIALIZER;

/* Gives the spare handle a thread to name. */
static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

/* Installs the spare's handle in place of its own under the gate, then writes shared. */
static void* rewriting(void* argument)
{
    struct Task* task = argument;
    pthread_mutex_lock(&gate);
    task->thread = task->spare;
    pthread_mutex_unlock(&gate);
    shared += 1;
    return NULL;
}

/* Writes nothing the handle depends on, but may for all the caller sees. */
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
    pthread_mutex_lock(&gate);
    pthread_create(handle, NULL, rewriting, registry);
    pthread_t writer = *handle;
    pthread_mutex_unlock(&gate);
    registry->value = !pthread_equal(registry->thread, writer);
    pthread_join(writer, NULL);
    int seen = shared + registry->value;
    pthread_join(registry->spare, NULL);
    return seen;
}
