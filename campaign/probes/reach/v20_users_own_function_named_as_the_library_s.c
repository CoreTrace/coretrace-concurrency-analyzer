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
    pthread_t thread;
    pthread_t spare;
};

void report(void* seen);
void accept(struct Task* one);
struct Task task;
static int shared;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    (void)argument;
    accept(&task);
    shared += 1;
    return NULL;
}

int main(void)
{
    
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_detach(task.spare);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
