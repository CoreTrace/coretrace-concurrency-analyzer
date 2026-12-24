// SPDX-License-Identifier: Apache-2.0
// main puts the address of the task in a slot. The writer copies the two halves of that pointer,
// which a union lays over it, and through the copy puts the identifier of idle in its own handle,
// under the lock main reads it with: main's join may wait for idle while the writer still runs
// (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <pthread.h>
#include <stddef.h>
#include <stdint.h>

struct Task
{
    int count;
    pthread_t thread;
};

union Parts
{
    struct Task* whole;
    struct
    {
        uint32_t low;
        uint32_t high;
    } half;
};

struct Slot
{
    int used;
    union Parts parts;
};

static struct Task task;
static struct Slot slots[4];
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static struct Task* taken(void)
{
    union Parts copy = {&task};
    for (int i = 0; i < 4; ++i)
        if (slots[i].used)
        {
            copy.half.low = slots[i].parts.half.low;
            copy.half.high = slots[i].parts.half.high;
        }
    return copy.whole;
}

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    (void)argument;
    pthread_mutex_lock(&guard);
    taken()->thread = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return NULL;
}

int main(void)
{
    slots[1].used = 1;
    slots[1].parts.whole = &task;
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_mutex_lock(&guard);
    pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, NULL);
    return shared;
}
