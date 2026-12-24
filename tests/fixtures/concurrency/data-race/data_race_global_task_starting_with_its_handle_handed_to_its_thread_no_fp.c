// SPDX-License-Identifier: Apache-2.0
// The handle is the first field of the task, whose address it shares. The writer is handed the task
// and writes another field of it, and main's join ends it before main reads shared (#249, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    int count;
};

static int shared;
static struct Task task;

static void* writer(void* argument)
{
    struct Task* held = argument;
    held->count += 1;
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
