// SPDX-License-Identifier: Apache-2.0
// The task keeps its own address beside a text main fills and writes to a pipe: report, which
// another unit defines, cannot reach the handle, and main's join ends the writer before main reads
// shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>
#include <string.h>
#include <unistd.h>

struct Task
{
    char text[16];
    pthread_t thread;
    struct Task* self;
    char label[8];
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
    strcpy(task.label, "writer");
    if (write(channel, task.label, sizeof task.label) < 0)
        return 1;
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
