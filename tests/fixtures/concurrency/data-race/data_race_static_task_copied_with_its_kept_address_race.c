// SPDX-License-Identifier: Apache-2.0
// The writer calls report, which another unit defines. It hands it a copy of the task, which holds
// the address the task keeps of itself: report may put another identifier in the handle, main's
// join may then wait for another thread, and the writer still run (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    struct Task* self;
};

void report(struct Task* seen);

static int shared;
static struct Task task;

static void* writer(void* argument)
{
    struct Task copy = *(struct Task*)argument;
    report(&copy);
    shared += 1;
    return NULL;
}

int main(void)
{
    task.self = &task;
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
