// SPDX-License-Identifier: Apache-2.0
// serve has start start the writer into the handle of its task and, asked to wait, joins it. main
// reads shared, asked or not, then joins the writer serve left running (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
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

static void serve(struct Task* task, int wait)
{
    start(task);
    if (wait)
        pthread_join(task->thread, NULL);
}

int main(int argc, char** argv)
{
    (void)argv;
    struct Task task = {0};
    serve(&task, argc > 1);
    int seen = shared;
    if (argc <= 1)
        pthread_join(task.thread, NULL);
    return seen;
}
