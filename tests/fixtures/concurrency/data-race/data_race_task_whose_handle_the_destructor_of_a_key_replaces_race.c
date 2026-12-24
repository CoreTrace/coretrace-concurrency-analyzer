// SPDX-License-Identifier: Apache-2.0
// A function makes a key with the destructor it is handed, which the runtime runs once the writer
// returns: it puts the identifier of idle in the handle of the writer, under the lock main reads it
// with: main's join may wait for idle while the writer still runs (#241, #267).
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
static pthread_key_t key;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void change(void* value)
{
    pthread_mutex_lock(&guard);
    task.thread = *(pthread_t*)value;
    pthread_mutex_unlock(&guard);
}

static void keep(void (*end)(void*))
{
    pthread_key_create(&key, end);
}

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    (void)argument;
    pthread_mutex_lock(&guard);
    pthread_setspecific(key, &spare);
    pthread_mutex_unlock(&guard);
    shared += 1;
    return NULL;
}

int main(void)
{
    keep(change);
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_mutex_lock(&guard);
    pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
    return shared;
}
