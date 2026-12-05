// SPDX-License-Identifier: Apache-2.0
// The handle lies in a global of external linkage, and the thread is handed a pointer read from
// memory: analysed alone, the unit is all the code there is, and it keeps only another
// global's address (#241).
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
struct Task holder;
static struct Task other;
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
    pthread_create(&holder.spare, NULL, idle, NULL);
    registry = &other;
    pthread_create(&holder.thread, NULL, rewriting, registry);
    pthread_join(holder.thread, NULL);
    int seen = shared;
    pthread_join(holder.spare, NULL);
    return seen;
}
