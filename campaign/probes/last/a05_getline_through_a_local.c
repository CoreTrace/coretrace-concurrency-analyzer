// Truth: 1/1
// getline writes past the pointer it reads in `line`.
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

static void* work(void* argument)
{
    struct Task* mine = argument;
    (void)mine;
    char* line = (char*)&mine->thread; size_t size = sizeof mine->thread; if (getline(&line, &size, stdin) < 0) return NULL;
    shared += 1;
    return NULL;
}
int main(void)
{
    static struct Task task;
    task.count = 0;
    pthread_create(&spare, NULL, rest, NULL);

    pthread_create(&task.thread, NULL, work, &task);

    pthread_join(task.thread, NULL);
    return shared;
}
