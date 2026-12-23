// Truth: 0/0: nothing outside this unit may reach the task.
#include <pthread.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

struct Item
{
    struct Item* next;
};
struct Task
{
    pthread_t thread;
    struct Item* first;
    struct Item** last;
};

void report(void);
static struct Task task = {.first = NULL, .last = &task.first};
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
