// SPDX-License-Identifier: Apache-2.0
// The task holds its two handles in an array, the thread's first and the spare's second. The helper
// hands its new thread a pointer to the first element, the handle itself inside the object: the
// thread installs the spare's handle through it, under the gate the creation and the copy of its
// identifier are made under; main joins that copy, then reads shared (#241).
// Expected: main's read of the handle without the gate races with replacing's write of it, and
// nothing else.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t handles[2];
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

/* Installs, through the pointer to its own handle and under the gate, the spare's handle. */
static void* replacing(void* argument)
{
    pthread_t* handle = argument;
    pthread_mutex_lock(&gate);
    handle[0] = handle[1];
    pthread_mutex_unlock(&gate);
    shared += 1;
    return NULL;
}

static pthread_t restart(struct Task* task, pthread_t* slot)
{
    pthread_join(task->handles[0], NULL);
    pthread_mutex_lock(&gate);
    pthread_create(&task->handles[0], NULL, replacing, slot);
    pthread_t writer = task->handles[0];
    pthread_mutex_unlock(&gate);
    return writer;
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.handles[1], NULL, idle, NULL);
    pthread_create(&task.handles[0], NULL, run, &task);
    pthread_t writer = restart(&task, &task.handles[0]);
    task.value = !pthread_equal(task.handles[0], writer);
    pthread_join(writer, NULL);
    int seen = shared + task.value;
    pthread_join(task.handles[1], NULL);
    return seen;
}
