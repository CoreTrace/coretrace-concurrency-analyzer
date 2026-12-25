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
static int ends[2];
static void* work(void* argument)
{
    struct Task* mine = argument;
    (void)mine;
    struct Task* one; (void)!read(ends[0], &one, sizeof one); one->thread = spare;
    shared += 1;
    return NULL;
}
int main(void)
{
    static struct Task task;
    task.count = 0;
    pthread_create(&spare, NULL, rest, NULL);
    if (pipe(ends)) return 1; struct Task* sent = &task; (void)!write(ends[1], &sent, sizeof sent);
    pthread_create(&task.thread, NULL, work, NULL);

    pthread_join(task.thread, NULL);
    return shared;
}
