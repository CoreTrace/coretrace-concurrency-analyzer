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
};

void report(void);
struct Task* shown;
static struct Task task;
static int shared;

static void* writer(void* argument)
{
    struct Task* mine = argument;
    shown = mine->self;
    report();
    shared += 1;
    return NULL;
}

int main(void)
{
    task.self = &task;
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
