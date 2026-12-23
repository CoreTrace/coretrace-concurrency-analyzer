// SPDX-License-Identifier: Apache-2.0
// serve writes the handle the self field of its task leads to, or starts a writer into the handle
// of the task. The writer, handed the task, copies its self field into for_peer, then raises shared
// under a lock. With an argument, main calls serve a second time, for a task whose field leads to
// the first: the write, before the start in the text, runs after it and puts idle's identifier in
// the writer's handle. The join waits for idle, and main reads shared while the writer may run
// (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. Two missing joins:
// the writer's with an argument, idle's without.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int value;
    pthread_t thread;
    struct Task* self;
    struct Task* for_peer;
};

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static int shared;
static pthread_t spare;
static struct Task first;
static struct Task second;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    struct Task* task = argument;
    task->for_peer = task->self;
    pthread_mutex_lock(&lock);
    shared += 1;
    pthread_mutex_unlock(&lock);
    return NULL;
}

static void serve(struct Task* task, int start)
{
    if (!start)
        task->self->thread = spare;
    if (start)
        pthread_create(&task->thread, NULL, writer, task);
}

int main(int argc, char** argv)
{
    (void)argv;
    first.self = &first;
    second.self = &first;
    pthread_create(&spare, NULL, idle, NULL);
    serve(&first, 1);
    if (argc > 1)
        serve(&second, 0);
    pthread_join(first.thread, NULL);
    return shared;
}
