// SPDX-License-Identifier: Apache-2.0
// main starts the writer, handed the task, into the task's handle, keeps a copy of that handle and
// starts the replacer, whose entry replace.c defines: it starts another thread into the same handle,
// replacing the writer's. main joins the replacer, then the task's handle: that join waits for the
// replacer's thread, and main reads shared while the writer may run. The writer is joined last,
// through the copy (#241).
// Expected: main's read of shared races with the writer, and nothing else.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    struct Task* self;
    struct Task* for_peer;
};

struct Task task;
static int shared;

void* replace(void* argument);

static void* writer(void* argument)
{
    struct Task* started = argument;
    started->for_peer = started->self;
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_t replacer;
    task.self = &task;
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_t started = task.thread;
    pthread_create(&replacer, NULL, replace, NULL);
    pthread_join(replacer, NULL);
    pthread_join(task.thread, NULL);
    int seen = shared;
    pthread_join(started, NULL);
    return seen;
}
