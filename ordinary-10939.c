#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct Link { struct Link* next; struct Link* previous; };
struct Task
{
    int count;
    int seen;
    int* target;
    struct { int a; int b; } inner;
    pthread_t thread;
    pthread_t second;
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
    task.inner.b = 4;
    if (task.target != NULL)
        *task.target = 6;
    if (current == NULL)
        return NULL;
    shared += 1;
    return NULL;
}

static int apart;
static void* rest(void* argument)
{
    (void)argument;
    apart += 1;
    return NULL;
}

static int run(void)
{
    current = &task;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    pthread_create(&task.thread, NULL, work, NULL);
    pthread_create(&task.second, NULL, rest, NULL);
    pthread_join(task.thread, NULL);
    pthread_join(task.second, NULL);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}

int main(void)
{
    return run() + run();
}
