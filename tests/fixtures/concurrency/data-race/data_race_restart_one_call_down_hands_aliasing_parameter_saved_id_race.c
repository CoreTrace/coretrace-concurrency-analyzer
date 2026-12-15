// SPDX-License-Identifier: Apache-2.0
// A helper joins the thread in the handle it is handed, then restarts it on another parameter; it
// is reached through one more function, which hands it both parameters on, and main passes the same
// object for both (#241). The thread installs the spare's handle in place of its own under the gate
// the creation and the copy of its identifier are made under; the join waits for that copy, then
// shared is read. Expected: the race between the read of the handle without the gate and
// rewriting's write of it, and nothing else.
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
    pthread_join(task->thread, NULL);
    pthread_mutex_lock(&gate);
    pthread_create(&task->thread, NULL, rewriting, other);
    pthread_t writer = task->thread;
    pthread_mutex_unlock(&gate);
    return writer;
}

static pthread_t outer(struct Task* task, struct Task* other)
{
    pthread_t writer = restart(task, other);
    return writer;
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, run, &task);
    pthread_t writer = outer(&task, &task);
    task.value = !pthread_equal(task.thread, writer);
    pthread_join(writer, NULL);
    int seen = shared + task.value;
    pthread_join(task.spare, NULL);
    return seen;
}
