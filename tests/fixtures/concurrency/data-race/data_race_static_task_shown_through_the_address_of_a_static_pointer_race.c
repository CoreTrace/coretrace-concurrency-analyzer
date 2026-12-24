// SPDX-License-Identifier: Apache-2.0
// A static pointer leads to the task, and main hands the pointer's address to show, which hands
// what it reads there to report, which another unit defines and the writer calls: report may put
// another identifier in the handle, main's join may then wait for another thread, and the writer
// still run (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

void report(struct Task* seen);
static int shared;
static struct Task task;
static struct Task* current;

static void* writer(void* argument)
{
    (void)argument;
    report(NULL);
    shared += 1;
    return NULL;
}

void show(struct Task** from)
{
    report(*from);
}

int main(void)
{
    current = &task;
    show(&current);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
