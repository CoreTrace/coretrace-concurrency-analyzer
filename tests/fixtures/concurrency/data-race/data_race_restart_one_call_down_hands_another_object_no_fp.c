// SPDX-License-Identifier: Apache-2.0
// The helper reached through one more function, handed two objects (#241).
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

/* Installs the spare's handle in place of its own, then writes shared. */
static void* rewriting(void* argument)
{
    struct Task* task = argument;
    task->thread = task->spare;
    shared += 1;
    return NULL;
}

static void restart(struct Task* task, struct Task* other)
{
    pthread_join(task->thread, NULL);
    pthread_create(&task->thread, NULL, rewriting, other);
}

static void outer(struct Task* task, struct Task* other)
{
    restart(task, other);
}

int main(void)
{
    struct Task task = {0};
    struct Task other = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, run, &task);
    outer(&task, &other);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(task.spare, NULL);
    return seen;
}
