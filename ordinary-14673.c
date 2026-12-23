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
    struct timespec since;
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
    (void)argument;
    printf("running\n");
    if (task.target != NULL)
        *task.target = 6;
    clock_gettime(CLOCK_MONOTONIC, &task.since);
    if (current == NULL)
        return NULL;
    shared += 1;
    return NULL;
}

void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, work, &other);
}

void stop(struct Task* one)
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
        again = shared < 5;
    }
    int result = 0;
    result += shared;
    return result;
}
