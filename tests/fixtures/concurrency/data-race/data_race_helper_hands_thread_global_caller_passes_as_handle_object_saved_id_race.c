// SPDX-License-Identifier: Apache-2.0
// A helper starts a thread into the handle of the object it is handed, on a global; main hands it
// that global, so the thread may replace its own handle (#241). The thread installs the spare's
// handle in place of its own under the gate the creation and the copy of its identifier are made
// under; the join waits for that copy, then shared is read. Expected: the race between the read of
// the handle without the gate and rewriting's write of it, and nothing else.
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

static pthread_t start(struct Task* object)
{
    pthread_mutex_lock(&gate);
    pthread_create(&object->thread, NULL, rewriting, &task);
    pthread_t writer = object->thread;
    pthread_mutex_unlock(&gate);
    return writer;
}

int main(void)
{
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_t writer = start(&task);
    task.value = !pthread_equal(task.thread, writer);
    pthread_join(writer, NULL);
    int seen = shared + task.value;
    pthread_join(task.spare, NULL);
    return seen;
}
