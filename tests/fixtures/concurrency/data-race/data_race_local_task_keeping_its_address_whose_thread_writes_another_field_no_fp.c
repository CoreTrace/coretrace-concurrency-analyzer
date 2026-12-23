// SPDX-License-Identifier: Apache-2.0
// main keeps the address of its local task in the task itself, then starts the writer into its
// handle. The writer writes another field of the task: main's join waits for it before main reads
// shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t thread;
    int rounds;
    struct Task* self;
};

static int shared;

static void* writer(void* argument)
{
    struct Task* task = argument;
    task->rounds += 1;
    shared += 1;
    return NULL;
}

int main(void)
{
    struct Task task = {0};
    task.self = &task;
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
