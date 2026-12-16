// SPDX-License-Identifier: Apache-2.0
// The helper of the first race fixture hands the same object to a thread that writes nothing
// through what it is handed: it cannot replace its handle (#241).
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

/* Writes nothing through its argument. */
static void* counting(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static void restart(struct Task* task, struct Task* other)
{
    pthread_join(task->thread, NULL);
    pthread_create(&task->thread, NULL, counting, other);
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, run, &task);
    restart(&task, &task);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(task.spare, NULL);
    return seen;
}
