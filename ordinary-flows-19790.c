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
    char buffer[16];
    int slots[4];
    pthread_t thread;
};

void elsewhere(void);
static int shared;
static int other;
static int total;
static int total_length;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;

static void* work(void* argument)
{
    struct Task* task = argument;
    task->count += 1;
    if (task->target != NULL)
        *task->target = 6;
    int* one = other ? &task->count : &task->seen;
    *one += 1;
    shared += 1;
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
}

static void stop(struct Task* one)
{
    pthread_t started = one->thread;
    pthread_join(started, NULL);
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
    struct Task* task = malloc(sizeof *task);
    if (task == NULL)
        return 1;
    for (int round = 0; round < 3; ++round)
    {
        task->count = 0;
        task->seen = 0;
        task->target = NULL;
        serve(task);
    }
    int result = 0;
    result += shared;
    result += task->count;
    free(task);
    return result;
}
