// SPDX-License-Identifier: Apache-2.0
// A helper is handed a handle and the object it lies in, and starts a thread that writes
// another field of that object: it does not replace its handle (#241).
// Expected: no race: main's join waits for valuing.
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

/* Writes the task's value, not its handle, then shared. */
static void* valuing(void* argument)
{
    struct Task* task = argument;
    task->value = 1;
    shared += 1;
    return NULL;
}

static void spawn_into(pthread_t* handle, void* (*entry)(void*), struct Task* argument)
{
    pthread_create(handle, NULL, entry, argument);
}

int main(void)
{
    struct Task task = {0};
    pthread_create(&task.spare, NULL, idle, NULL);
    spawn_into(&task.thread, valuing, &task);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(task.spare, NULL);
    return seen;
}
