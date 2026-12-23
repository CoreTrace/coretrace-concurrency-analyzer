// SPDX-License-Identifier: Apache-2.0
// A static pointer keeps the address of the task, which start and stop, functions other units may
// call, take from main. The writer calls report, which another unit defines and which cannot reach
// the handle: stop's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

void report(void);
static struct Task* current;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    report();
    shared += 1;
    return NULL;
}

void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, writer, NULL);
}

void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

int main(void)
{
    struct Task task = {0};
    current = &task;
    start(&task);
    stop(&task);
    return current != NULL ? shared : 1;
}
