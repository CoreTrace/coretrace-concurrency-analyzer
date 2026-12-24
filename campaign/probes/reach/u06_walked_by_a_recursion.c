// Truth: 1/0: report may reach the task and replace its handle.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

struct Task
{
    pthread_t thread;
    void* slots[4];
};

void report(void);
void report_any(void* seen);
static struct Task task;
static int shared;
static void walk(void** from, int left)
{
    if (left == 0)
        return;
    if (*from != NULL)
        report_any(*from);
    walk(from + 1, left - 1);
}

static void* writer(void* argument)
{
    (void)argument;
    report();
    shared += 1;
    return NULL;
}

int main(void)
{
    task.slots[3] = &task;
    walk(task.slots, 4);
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
