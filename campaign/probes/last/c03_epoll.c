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
struct epoll_event { unsigned events; void* ptr; };
int epoll_ctl(int, int, int, struct epoll_event*);
int epoll_wait(int, struct epoll_event*, int, int);
static int queue;
static void* work(void* argument)
{
    struct Task* mine = argument;
    (void)mine;
    struct epoll_event one; epoll_wait(queue, &one, 1, -1); struct Task* back = one.ptr; back->thread = spare;
    shared += 1;
    return NULL;
}
int main(void)
{
    struct Task task;
    task.count = 0;
    pthread_create(&spare, NULL, rest, NULL);
    struct epoll_event change = {1, &task}; epoll_ctl(queue, 1, 0, &change);
    pthread_create(&task.thread, NULL, work, NULL);

    pthread_join(task.thread, NULL);
    return shared;
}
