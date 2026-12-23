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
    atomic_long count;
};

void report(void);
static struct Task task;
static int shared;

static void* writer(void* argument)
{
    struct Task* mine = argument;
    printf("%ld\n", atomic_fetch_add(&mine->count, 1));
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
