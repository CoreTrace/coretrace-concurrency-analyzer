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
static int change(const void* a, const void* b) { struct Task* one = *(struct Task* const*)a; (void)b; one->thread = spare; return 0; }
static void* work(void* argument)
{
    struct Task* mine = argument;
    (void)mine;
    struct Task* both[2] = {mine, mine}; qsort(both, 2, sizeof both[0], change);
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
