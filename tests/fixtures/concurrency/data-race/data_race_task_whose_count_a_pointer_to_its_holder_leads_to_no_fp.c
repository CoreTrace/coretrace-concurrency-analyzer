// SPDX-License-Identifier: Apache-2.0
// An object holds the address of the task, and a static pointer that of the object. Through both,
// the writer counts in the task: that is not its handle. main's join ends the writer before main
// reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Task
{
    int count;
    pthread_t thread;
};

struct Holder
{
    int number;
    struct Task* held;
};

static struct Task task;
static struct Holder first;
static struct Holder* where = &first;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    where->held->count += 1;
    shared += 1;
    return NULL;
}

int main(void)
{
    first.held = &task;
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
