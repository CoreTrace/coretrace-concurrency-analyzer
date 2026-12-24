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
    struct Task* self;
    long count;
};

void report(void);
void report_copy(struct Task copy);
static struct Task task;
static int shared;

static void* writer(void* argument)
{
    (void)argument;
    report();
    shared += 1;
    return NULL;
}

int main(void)
{
    task.self = &task;
    report_copy(task);
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
