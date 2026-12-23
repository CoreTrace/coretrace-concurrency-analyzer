// SPDX-License-Identifier: Apache-2.0
// The task keeps its own address, whose bytes main writes to a pipe another unit may read. The
// writer calls report, which another unit defines: report may put another identifier in the handle,
// main's join may then wait for another thread, and the writer still run (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <stddef.h>
#include <unistd.h>

struct Task
{
    int count;
    pthread_t thread;
    struct Task* self;
};

void report(void);
extern int channel;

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
    if (write(channel, &task.self, sizeof task.self) < 0)
        return 1;
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
