// SPDX-License-Identifier: Apache-2.0
// A static pointer leads to the task, and the writer writes a field of the task through it, not the
// handle: main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

static int shared;
static struct Task task;
static struct Task* current;

static void* writer(void* argument)
{
    (void)argument;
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
