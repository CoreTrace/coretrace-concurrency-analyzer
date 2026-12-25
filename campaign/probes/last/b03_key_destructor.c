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
static pthread_key_t key;
static void change(void* value) { struct Task* one = value; one->thread = spare; }
static void* work(void* argument)
{
    struct Task* mine = argument;
    (void)mine;
    pthread_setspecific(key, mine);
    shared += 1;
    return NULL;
}
int main(void)
{
    static struct Task task;
    task.count = 0;
    pthread_create(&spare, NULL, rest, NULL);
    pthread_key_create(&key, change);
    pthread_create(&task.thread, NULL, work, &task);

    pthread_join(task.thread, NULL);
    return shared;
}
