// Truth: 2/0: the handle is replaced unsynchronized with the join, which may wait for idle.
#include <pthread.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

struct Task
{
    int count;
    char text[16];
    pthread_t thread;
    pthread_t spare;
    struct Task* self;
};

void report(void* seen);
static struct Task task;
static int shared;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void reset(struct Task** field)
{
    struct Task* owner = (struct Task*)((char*)field - offsetof(struct Task, self));
    owner->thread = owner->spare;
}

static void* writer(void* argument)
{
    (void)argument;
    reset(&task.self);
    shared += 1;
    return NULL;
}

int main(void)
{
    
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_detach(task.spare);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
