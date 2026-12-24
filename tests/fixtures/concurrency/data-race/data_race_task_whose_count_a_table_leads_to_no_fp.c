// SPDX-License-Identifier: Apache-2.0
// main puts the address of the task in the first free slot of a table, and the writer counts in the
// task it takes from there. The number that tells a slot is used is no part of the address beside
// it: main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

struct Slot
{
    int used;
    struct Task* task;
};

static struct Task task;
static struct Slot slots[4];
static int shared;

static void put(struct Task* one)
{
    for (int i = 0; i < 4; ++i)
        if (!slots[i].used)
        {
            slots[i].used = 1;
            slots[i].task = one;
            return;
        }
}

static struct Task* take(void)
{
    for (int i = 0; i < 4; ++i)
        if (slots[i].used)
        {
            slots[i].used = 0;
            return slots[i].task;
        }
    return &task;
}

static void* writer(void* argument)
{
    (void)argument;
    take()->count += 1;
    shared += 1;
    return NULL;
}

int main(void)
{
    put(&task);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
