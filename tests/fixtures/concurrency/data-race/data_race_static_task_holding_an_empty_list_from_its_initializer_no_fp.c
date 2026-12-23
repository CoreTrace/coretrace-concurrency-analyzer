// SPDX-License-Identifier: Apache-2.0
// The task holds the head of an empty list, which leads to itself from the task's initial value on,
// and gives its address to nothing else: report, which another unit defines, cannot reach the
// handle, and main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <stddef.h>

struct Link
{
    struct Link* next;
    struct Link* previous;
};
struct Task
{
    int count;
    struct Link waiting;
    pthread_t thread;
};

void report(void);
static int shared;
static struct Task task = {.waiting = {&task.waiting, &task.waiting}};

static void* writer(void* argument)
{
    (void)argument;
    if (task.waiting.next != &task.waiting)
        return NULL;
    report();
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
