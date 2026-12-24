// SPDX-License-Identifier: Apache-2.0
// main puts the address of the task in the first free atomic pointer of an array, and the writer
// counts in the task it takes from there. The processor exchanges the address as a number, which
// leads to the same place: main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

static struct Task task;
static _Atomic(struct Task*) current[4];
static int shared;

static void put(struct Task* one)
{
    for (int i = 0; i < 4; ++i)
    {
        struct Task* none = NULL;
        if (atomic_compare_exchange_strong(&current[i], &none, one))
            return;
    }
}

static struct Task* take(void)
{
    for (int i = 0; i < 4; ++i)
    {
        struct Task* one = atomic_exchange(&current[i], NULL);
        if (one != NULL)
            return one;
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
