// SPDX-License-Identifier: Apache-2.0
// clear makes two lists of the task empty, each head leading to itself, and main hands the second
// one's to report, which another unit defines and the writer calls: report may put another
// identifier in the handle, main's join may then wait for another thread, and the writer still run
// (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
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
    pthread_t thread;
    struct Link waiting;
    struct Link running;
};

void report(struct Link* seen);
static int shared;
static struct Task task;

static void* writer(void* argument)
{
    (void)argument;
    report(NULL);
    shared += 1;
    return NULL;
}

static void clear(struct Link* head)
{
    head->next = head;
    head->previous = head;
}

int main(void)
{
    clear(&task.waiting);
    clear(&task.running);
    report(task.running.next);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
