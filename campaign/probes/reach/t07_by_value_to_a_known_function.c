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
};

void report(void);
static struct Task task;
static int shared;
static int isSelf(struct Task copy)
{
    return copy.self != NULL;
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
    task.self = &task;
    if (!isSelf(task))
        return 1;
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
