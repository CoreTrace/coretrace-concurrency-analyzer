// Truth: 0/0: nothing but the creation writes the handle.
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
static struct Task* current;
static int shared;

static void* idle(void* argument)
{
    (void)argument;
    return NULL;
}

static void* writer(void* argument)
{
    (void)argument;
    current->thread = current->spare;
    shared += 1;
    return NULL;
}

int main(void)
{
    current = &other;
    pthread_create(&task.spare, NULL, idle, NULL);
    pthread_detach(task.spare);
    pthread_create(&task.thread, NULL, writer, NULL);
    pthread_join(task.thread, NULL);
    return shared;
}
