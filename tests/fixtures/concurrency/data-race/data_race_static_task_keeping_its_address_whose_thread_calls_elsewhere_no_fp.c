// SPDX-License-Identifier: Apache-2.0
// The writer calls report, which another unit defines. The task keeps its own address, as an empty
// list's head does, and gives it to nothing else: report cannot reach the handle, and main's join
// ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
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
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
