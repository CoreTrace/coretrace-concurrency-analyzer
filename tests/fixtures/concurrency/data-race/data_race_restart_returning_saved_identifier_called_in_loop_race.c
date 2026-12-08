// SPDX-License-Identifier: Apache-2.0
// main calls the helper twice in a loop and joins only the identifier the last call returns: the
// value names the thread of the last call alone, and the first thread is never joined (#241).
// Expected: the read of the handle races with rewriting's write of it, main's read of shared and
// the two rewriting threads race on shared, and the first thread is not joined.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};

static int shared;
static pthread_mutex_t gate = PTHREAD_MUTEX_INITIALIZER;

/* Gives the spare handle a thread to name. */
static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

/* The first thread in the handle. */
static void* run(void* argument)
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

static pthread_t restart(struct Task* task, struct Task* other)
{
    pthread_mutex_lock(&gate);
    pthread_create(&task->thread, NULL, rewriting, other);
    pthread_t writer = task->thread;
    pthread_mutex_unlock(&gate);
    return writer;
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_t writer = 0;
    for (int round = 0; round < 2; ++round)
        writer = restart(&task, &task);
    task.value = !pthread_equal(task.thread, writer);
    pthread_join(writer, NULL);
    int seen = shared + task.value;
    pthread_join(task.spare, NULL);
    return seen;
}
