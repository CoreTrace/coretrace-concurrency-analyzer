// Truth: 0/0: nothing outside this unit may reach the task.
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
static struct Task task;
long total;
static int shared;

static void* writer(void* argument)
{
    struct Task* mine = argument;
    total += mine->count;
    report();
    shared += 1;
    return NULL;
}

int main(void)
{
    task.self = &task;
    task.count = 3;
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
