// SPDX-License-Identifier: Apache-2.0
// again has start start a writer into the handle of its task, joins it, and has start start another
// one there, which main joins before it reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int rounds;
    pthread_t thread;
};

static int shared;

static void* writer(void* argument)
{
    (void)argument;
    shared += 1;
    return NULL;
}

static void start(struct Task* task)
{
    pthread_create(&task->thread, NULL, writer, NULL);
}

static void again(struct Task* task)
{
    start(task);
    pthread_join(task->thread, NULL);
    start(task);
}

int main(void)
{
    struct Task task = {0};
    again(&task);
    pthread_join(task.thread, NULL);
    return shared;
}
