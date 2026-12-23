// SPDX-License-Identifier: Apache-2.0
// A static pointer, which this unit alone names, leads to the task: report, which another unit
// defines, cannot reach the handle, and main's join ends the writer before main reads shared (#241,
// #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

void report(void);
static int shared;
static struct Task task;
static struct Task* current;

static void* writer(void* argument)
{
    (void)argument;
    report();
    current->count += 1;
    shared += 1;
    return NULL;
}

int main(void)
{
    current = &task;
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
