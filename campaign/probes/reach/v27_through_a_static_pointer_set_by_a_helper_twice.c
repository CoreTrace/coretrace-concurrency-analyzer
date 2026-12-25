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
static struct Task other;
static struct Task* last;
static int shared;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void keep(struct Task* one)
{
    last = one;
}

static void* writer(void* argument)
{
    (void)argument;
    last->thread = last->spare;
    shared += 1;
    return NULL;
}

int main(void)
{
    keep(&other);
    keep(&task);
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_detach(task.spare);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
