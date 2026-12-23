// SPDX-License-Identifier: Apache-2.0
// The task, which comes from malloc, keeps its own address; strcpy fills a text of it and free
// takes it back. The writer calls report, which another unit defines and which cannot reach the
// handle: stop's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

struct Task
{
    int count;
    struct Task* self;
    char text[16];
    pthread_t thread;
};

void report(void);
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    report();
    shared += 1;
    return NULL;
}

static void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, writer, NULL);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

static void run(struct Task* one)
{
    start(one);
    stop(one);
}

int main(void)
{
    struct Task* task = malloc(sizeof *task);
    if (task == NULL)
        return 1;
    task->self = task;
    strcpy(task->text, "writer");
    run(task);
    free(task);
    return shared;
}
