#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct Link { struct Link* next; struct Link* previous; };
struct Task
{
    pthread_t thread;
    pthread_t second;
    int count;
    int seen;
    int* target;
    char buffer[16];
    int slots[4];
};

void elsewhere(void);
static struct Task task;
static struct Task* current;
static int shared;
static int other;
static int total;
static int total_length;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;

static void* work(void* argument)
{
    struct Task* task = argument;
    task->count = 2;
    task->seen = task->count + 1;
    if (task->target != NULL)
        *task->target = 6;
    int* one = other ? &task->count : &task->seen;
    *one += 1;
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

static int beside_count;
static void* beside_work(void* argument)
{
    (void)argument;
    beside_count += 1;
    return NULL;
}

static void start(struct Task* one)
{
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_create(&one->thread, &attributes, work, one);
    pthread_create(&one->second, NULL, rest, NULL);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
    pthread_join(one->second, NULL);
}

static void serve(struct Task* one)
{
    start(one);
    pthread_t mine;
    pthread_create(&mine, NULL, beside_work, NULL);
    pthread_join(mine, NULL);
    stop(one);
}

int main(void)
{
    current = &task;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    serve(&task);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}
