// SPDX-License-Identifier: Apache-2.0
// main copies the bytes of the address of the task into a message. The writer puts them together
// again one by one, and through that address puts the identifier of idle in its own handle, under
// the lock main reads it with: main's join may wait for idle while the writer still runs (#241,
// #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <pthread.h>
#include <stddef.h>
#include <string.h>

struct Task
{
    int count;
    pthread_t thread;
};

struct Message
{
    int kind;
    unsigned char bytes[16];
};

static struct Task task;
static struct Message messages[4];
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static struct Task* received(void)
{
    struct Task* one = &task;
    for (int i = 0; i < 4; ++i)
        if (messages[i].kind == 1)
            for (size_t j = 0; j < sizeof one; ++j)
                ((unsigned char*)&one)[j] = messages[i].bytes[j];
    return one;
}

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    (void)argument;
    pthread_mutex_lock(&guard);
    received()->thread = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return NULL;
}

int main(void)
{
    struct Task* one = &task;
    messages[1].kind = 1;
    memcpy(messages[1].bytes, &one, sizeof one);
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_mutex_lock(&guard);
    pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
    return shared;
}
