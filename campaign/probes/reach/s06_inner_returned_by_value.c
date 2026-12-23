// Truth: 1/0: report may reach the task and replace its handle.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

struct Link
{
    void* at;
    long count;
};
struct Task
{
    pthread_t thread;
    struct Link link;
};

void report(void);
void report_link(struct Link copy);
static struct Task task;
static int shared;
static struct Link linkOf(const struct Task* from)
{
    return from->link;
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
    task.link.at = &task;
    report_link(linkOf(&task));
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
