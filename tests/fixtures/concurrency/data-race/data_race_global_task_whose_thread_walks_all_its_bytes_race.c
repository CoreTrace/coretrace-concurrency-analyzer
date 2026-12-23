// SPDX-License-Identifier: Apache-2.0
// The writer clears its whole task along a pointer to its first byte, under the lock main reads the
// handle with: the handle is among those bytes, and main's join may not wait for the writer (#241,
// #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    char text[16];
    pthread_t thread;
};

static struct Task task;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    pthread_mutex_lock(&guard);
    unsigned char* at = (unsigned char*)&task;
    for (size_t i = 0; i < sizeof task; ++i)
        *at++ = 0;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_mutex_lock(&guard);
    pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
    return shared;
}
