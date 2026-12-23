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
    int step = argument != NULL ? *(int*)argument : 1;
    task.count += 1;
    if (task.target != NULL)
        *task.target = 6;
    clock_gettime(CLOCK_MONOTONIC, &task.since);
    if (current == NULL)
        return NULL;
    shared += step;
    return NULL;
}

static int run(void)
{
    current = &task;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    pthread_create(&task.thread, NULL, work, &other);
    pthread_join(task.thread, NULL);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}

int main(void)
{
    return run() + run();
}
