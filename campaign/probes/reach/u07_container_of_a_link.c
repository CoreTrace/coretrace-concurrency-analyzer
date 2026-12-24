// Truth: 1/0: report may reach the task and replace its handle.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

struct Link
{
    struct Link* next;
};
struct Task
{
    pthread_t thread;
    struct Link link;
};

void report(void);
void report_of(struct Task* seen);
static struct Task task;
static int shared;
static struct Task* taskOf(struct Link* link)
{
    return (struct Task*)((char*)link - offsetof(struct Task, link));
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
    task.link.next = &task.link;
    report_of(taskOf(task.link.next));
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
