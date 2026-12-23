// SPDX-License-Identifier: Apache-2.0
// main starts the writer into the handle of its task, and joins that handle before it reads shared.
// The writer hands a field of the task to step, which another unit defines (#241, #267).
#include <pthread.h>
#include <stddef.h>

struct Task
{
    pthread_t other;
    int count;
    pthread_t thread;
};

static struct Task task;
static int shared;

void step(int* count);

static void* writer(void* argument)
{
    (void)argument;
    step(&task.count);
    shared += 1;
    return NULL;
}

int main(void)
{
    task.other = pthread_self();
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
