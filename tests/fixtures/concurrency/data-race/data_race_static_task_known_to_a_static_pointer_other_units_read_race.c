// SPDX-License-Identifier: Apache-2.0
// A static pointer leads to the task, and one other units may read leads to that pointer. The
// writer calls report, which another unit defines: report may put another identifier in the handle,
// main's join may then wait for another thread, and the writer still run (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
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
struct Task** shown;

static void* writer(void* argument)
{
    (void)argument;
    report();
    shared += 1;
    return NULL;
}

int main(void)
{
    current = &task;
    shown = &current;
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
