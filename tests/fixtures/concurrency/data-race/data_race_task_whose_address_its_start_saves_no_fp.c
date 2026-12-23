// SPDX-License-Identifier: Apache-2.0
// start saves the address of the task it is handed, and the writer counts through it: the call of
// start names the task, and the count is not its handle. stop's join ends the writer before main
// reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

static struct Task task;
static struct Task* current;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    current->count += 1;
    shared += 1;
    return NULL;
}

static void start(struct Task* one)
{
    current = one;
    pthread_create(&one->thread, NULL, writer, NULL);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

int main(void)
{
    start(&task);
    stop(&task);
    return shared;
}
