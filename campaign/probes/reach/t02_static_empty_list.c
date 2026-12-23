// Truth: 0/0: nothing outside this unit may reach the task.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

struct Link
{
    struct Link* next;
    struct Link* previous;
};
struct Task
{
    pthread_t thread;
    struct Link waiting;
};

void report(void);
static struct Task task = {.waiting = {&task.waiting, &task.waiting}};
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
    
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
