// SPDX-License-Identifier: Apache-2.0
// main starts the writer into the handle of a task other units name, and joins that handle before
// it reads shared. The writer calls step, which another unit defines (#241, #267).
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
    int rounds;
};

struct Task task;
static int shared;

void step(void);

static void* writer(void* argument)
{
    (void)argument;
    step();
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
