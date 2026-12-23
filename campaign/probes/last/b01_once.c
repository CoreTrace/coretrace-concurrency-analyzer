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

struct Task { int count; pthread_t thread; struct Task* self; int* target; char text[32]; };
static int shared;
static pthread_t spare;
static void* rest(void* argument) { return argument; }
static struct Task* now;
static pthread_once_t once = PTHREAD_ONCE_INIT;
static void change(void) { now->thread = spare; }
static void* work(void* argument)
{
    struct Task* mine = argument;
    (void)mine;
    pthread_once(&once, change);
    shared += 1;
    return NULL;
}
int main(void)
{
    static struct Task task;
    task.count = 0;
    pthread_create(&spare, NULL, rest, NULL);
    now = &task;
    pthread_create(&task.thread, NULL, work, &task);

    pthread_join(task.thread, NULL);
    return shared;
}
