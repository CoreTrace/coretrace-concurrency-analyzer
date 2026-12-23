// Truth: 1/1
#include <errno.h>
#include <pthread.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <stdatomic.h>
struct Task { int count; pthread_t thread; struct Task* self; int* target; char text[32]; };
static int shared;
static pthread_t spare;
static void* rest(void* argument) { return argument; }
static _Atomic(struct Task*) slot;
static void* work(void* argument)
{
    struct Task* mine = argument;
    (void)mine;
    struct Task* one = atomic_exchange(&slot, NULL); if (one != NULL) one->thread = spare;
    shared += 1;
    return NULL;
}
int main(void)
{
    struct Task task;
    task.count = 0;
    pthread_create(&spare, NULL, rest, NULL);
    atomic_store(&slot, &task);
    pthread_create(&task.thread, NULL, work, NULL);

    pthread_join(task.thread, NULL);
    return shared;
}
