// SPDX-License-Identifier: Apache-2.0
// The writer calls report, which another unit defines. A field of the task leads to an object other
// units name, and the address of the task is stored there: report may put another identifier in the
// handle, main's join may then wait for another thread, and the writer still run (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    struct Task* self;
};

void report(void);

static int shared;
static struct Task task;
struct Task shown;

static void* writer(void* argument)
{
    (void)argument;
    report();
    shared += 1;
    return NULL;
}

int main(void)
{
    task.self = &shown;
    task.self->self = &task;
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
