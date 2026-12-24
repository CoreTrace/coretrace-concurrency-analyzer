#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct Link { struct Link* next; struct Link* previous; };
struct Task
{
    pthread_t thread;
    int count;
    int seen;
    int* target;
    char buffer[16];
    int slots[4];
};

void elsewhere(void);
struct Task task;
static struct Task* current;
static int shared;
static int other;
static int total;
static int total_length;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;

static void* work(void* argument)
{
    int step = argument != NULL ? *(int*)argument : 1;
    pthread_mutex_lock(&guard);
    total += 1;
    pthread_mutex_unlock(&guard);
    if (task.target != NULL)
        *task.target = 6;
    if (current == NULL)
        return NULL;
    memcpy(task.buffer, "worker", 7);
    shared += step;
    return NULL;
}

static void start(struct Task* one)
{
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_create(&one->thread, &attributes, work, &other);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

int main(void)
{
    int again = 1;
    while (again)
    {
        current = &task;
        task.count = 0;
        task.seen = 0;
        task.target = NULL;
        start(&task);
        stop(&task);
        start(&task);
        stop(&task);
        again = shared < 5;
    }
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}
