// SPDX-License-Identifier: Apache-2.0
// A helper joins the thread in its task's handle, then restarts it on the pointer it reads in the
// task, which a thread it does not join may point at the task itself meanwhile: restart's read of
// the pointer races with that thread's write of it (#241). The thread installs the spare's handle
// in place of its own under the gate the creation and the copy of its identifier are made under;
// the join waits for that copy, then shared is read. Expected: restart's read of the pointer races
// with meddler's write of it, and the race between the read of the handle without the gate and
// rewriting's write of it, and nothing else.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
    struct Task* self;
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

/* Points the task at itself, while restart may read where it points. */
static void* meddler(void* argument)
{
    struct Task* task = argument;
    task->self = task;
    return NULL;
}

static pthread_t restart(struct Task* task)
{
    pthread_join(task->thread, NULL);
    pthread_mutex_lock(&gate);
    pthread_create(&task->thread, NULL, rewriting, task->self);
    pthread_t writer = task->thread;
    pthread_mutex_unlock(&gate);
    return writer;
}

int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    task.self = &other;
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, run, &task);
    pthread_t meddling;
    pthread_create(&meddling, NULL, meddler, &task);
    pthread_t writer = restart(&task);
    task.value = !pthread_equal(task.thread, writer);
    pthread_join(writer, NULL);
    int seen = shared + task.value;
    pthread_join(task.spare, NULL);
    pthread_join(meddling, NULL);
    return seen;
}
