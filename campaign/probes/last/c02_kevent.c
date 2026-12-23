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
#include <sys/event.h>
#include <sys/time.h>
struct Task { int count; pthread_t thread; struct Task* self; int* target; char text[32]; };
static int shared;
static pthread_t spare;
static void* rest(void* argument) { return argument; }
static int queue;
static void* work(void* argument)
{
    struct Task* mine = argument;
    (void)mine;
    struct kevent one; kevent(queue, NULL, 0, &one, 1, NULL); struct Task* back = one.udata; back->thread = spare;
    shared += 1;
    return NULL;
}
int main(void)
{
    struct Task task;
    task.count = 0;
    pthread_create(&spare, NULL, rest, NULL);
    queue = kqueue(); struct kevent change; EV_SET(&change, 1, EVFILT_USER, EV_ADD | EV_CLEAR, NOTE_TRIGGER, 0, &task); kevent(queue, &change, 1, NULL, 0, NULL);
    pthread_create(&task.thread, NULL, work, NULL);

    pthread_join(task.thread, NULL);
    return shared;
}
