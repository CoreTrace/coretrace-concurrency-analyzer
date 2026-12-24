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
static char* copied;
static void* work(void* argument)
{
    struct Task* mine = argument;
    (void)mine;
    struct Task* one; memcpy(&one, copied, sizeof one); one->thread = spare;
    shared += 1;
    return NULL;
}
int main(void)
{
    struct Task task;
    task.count = 0;
    pthread_create(&spare, NULL, rest, NULL);
    struct Task* sent = &task; copied = malloc(sizeof sent); memcpy(copied, &sent, sizeof sent);
    pthread_create(&task.thread, NULL, work, NULL);

    pthread_join(task.thread, NULL);
    return shared;
}
