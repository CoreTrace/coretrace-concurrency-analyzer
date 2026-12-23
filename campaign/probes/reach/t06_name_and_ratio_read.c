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
    char name[16];
    double ratio;
};

void report(void);
static struct Task task;
static int shared;

static void* writer(void* argument)
{
    struct Task* mine = argument;
    putchar(mine->name[0]);
    printf("%f\n", mine->ratio);
    shared += 1;
    return NULL;
}

int main(void)
{
    task.self = &task;
    task.name[0] = 97;
    task.ratio = 0.5;
    pthread_create(&task.thread, NULL, writer, &task);
    pthread_join(task.thread, NULL);
    return shared;
}
