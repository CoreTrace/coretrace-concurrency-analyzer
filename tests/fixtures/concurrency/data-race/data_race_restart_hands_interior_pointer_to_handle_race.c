// SPDX-License-Identifier: Apache-2.0
// The helper hands its new thread a pointer main makes point at the handle itself, inside the
// object the handle lies in: the thread installs the spare's handle through it (#241).
// Expected: main's read of shared after its join races with replacing, and so does the join with
// replacing's write of the handle.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    pthread_t spare;
};

static int shared;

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

/* Installs, through the pointer to its own handle, the handle stored right after it. */
static void* replacing(void* argument)
{
    pthread_t* handle = argument;
    *handle = *(handle + 1);
    shared += 1;
    return NULL;
}

static void restart(struct Task* task, pthread_t* slot)
{
    pthread_join(task->thread, NULL);
    pthread_create(&task->thread, NULL, replacing, slot);
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, run, &task);
    restart(&task, &task.thread);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(task.spare, NULL);
    return seen;
}
