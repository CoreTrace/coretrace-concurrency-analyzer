// Truth: 1/0: the handle may be replaced, and the join then waits for idle.
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

struct Task
{
    int count;
    char text[16];
    pthread_t thread;
    pthread_t spare;
    struct Task* self;
};

void report(void* seen);
static struct Task task;
static int shared;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    (void)argument;
    report(NULL);
    shared += 1;
    return NULL;
}

int main(void)
{
    task.self = &task;
    if (write(3, &task.self, sizeof task.self) < 0)
        return 1;
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_detach(task.spare);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
