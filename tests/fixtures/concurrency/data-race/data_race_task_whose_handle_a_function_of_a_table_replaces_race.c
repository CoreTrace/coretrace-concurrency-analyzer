// SPDX-License-Identifier: Apache-2.0
// The writer calls each function of a table. The second one puts the identifier of idle in the
// handle of the writer, under the lock main reads it with: main's join may wait for idle while the
// writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

static struct Task task;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void count(void)
{
    task.count += 1;
}

static void change(void)
{
    task.thread = spare;
}

static void (*const steps[2])(void) = {count, change};

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    (void)argument;
    pthread_mutex_lock(&guard);
    for (int i = 0; i < 2; ++i)
        steps[i]();
    pthread_mutex_unlock(&guard);
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_mutex_lock(&guard);
    pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
    return shared;
}
