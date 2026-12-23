// SPDX-License-Identifier: Apache-2.0
// The task keeps its own address, and main copies it byte by byte into an object other units name.
// The writer calls report, which another unit defines: report may put another identifier in the
// handle, main's join may then wait for another thread, and the writer still run (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
    struct Task* self;
};

void report(void);
struct Task shown;
static int shared;
static struct Task task;

static void* writer(void* argument)
{
    (void)argument;
    report();
    shared += 1;
    return NULL;
}

int main(void)
{
    task.self = &task;
    for (size_t i = 0; i < sizeof task; ++i)
        ((unsigned char*)&shown)[i] = ((const unsigned char*)&task)[i];
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
