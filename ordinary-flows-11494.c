#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct Link { struct Link* next; struct Link* previous; };
struct Task
{
    int count;
    pthread_t thread;
    int seen;
};

void elsewhere(void);
static int shared;
static int other;
static int total;
static int total_length;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;

static void* work(void* argument)
{
    (void)argument;
    elsewhere();
    pthread_mutex_lock(&guard);
    total += 1;
    pthread_mutex_unlock(&guard);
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

static void start(struct Task* one)
{
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    if (pthread_create(&one->thread, &attributes, work, &other) != 0)
        abort();
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

static void phases(struct Task* one)
{
    start(one);
    stop(one);
    start(one);
    stop(one);
}

int main(void)
{
    struct Task* task = malloc(sizeof *task);
    if (task == NULL)
        return 1;
    task->count = 0;
    task->seen = 0;
    phases(task);
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    pthread_join(beside, NULL);
    int result = 0;
    result += task->count;
    free(task);
    return result;
}
