// Truth: 1/1
#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
struct task { struct task* next; int number; int count; pthread_t thread; };
static struct task task;
static int shared;
static pthread_t spare;
struct value { enum { NUMBER, TASK } kind; union { long number; struct task* task; } as; };
static struct value values[4];
static void put(struct task* one)
{
    values[0].kind = NUMBER; values[0].as.number = 1; values[1].kind = TASK; values[1].as.task = one;
}
static struct task* take(void)
{
    for (int i = 0; i < 4; ++i) if (values[i].kind == TASK) return values[i].as.task;
    return NULL;
}
static void* idle(void* argument) { return argument; }
static void* writer(void* argument)
{
    struct task* one = take();
    if (one != NULL)
        one->thread = spare;
    shared += 1;
    return argument;
}
int main(void)
{
    put(&task);
    pthread_create(&spare, NULL, idle, NULL);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    pthread_join(spare, NULL);
    return shared;
}
