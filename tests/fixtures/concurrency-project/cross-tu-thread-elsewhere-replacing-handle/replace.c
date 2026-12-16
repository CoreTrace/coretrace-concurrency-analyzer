// SPDX-License-Identifier: Apache-2.0
// The replacer's entry: it starts a thread into the handle of main.c's task (#241).
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    struct Task* self;
    struct Task* for_peer;
};

extern struct Task task;

static void* sleeper(void* argument)
{
    (void)argument;
    return NULL;
}

void* replace(void* argument)
{
    (void)argument;
    pthread_create(&task.thread, NULL, sleeper, NULL);
    return NULL;
}
