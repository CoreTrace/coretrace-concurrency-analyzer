// Truth: ?
// A const function may not give back an address it was not handed: nothing is claimed of it.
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
struct Task* same(int* one) __attribute__((const));
static void* work(void* argument)
{
    struct Task* mine = argument;
    (void)mine;
    struct Task* one = same(&shared); one->thread = spare;
    shared += 1;
    return NULL;
}
int main(void)
{
    static struct Task task;
    task.count = 0;
    pthread_create(&spare, NULL, rest, NULL);
    struct Task* same_as = same((int*)&task); (void)same_as;
    pthread_create(&task.thread, NULL, work, &task);

    pthread_join(task.thread, NULL);
    return shared;
}
