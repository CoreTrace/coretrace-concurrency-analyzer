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
    struct Link waiting;
    char text[16];
    pthread_t thread;
    pthread_t second;
};

void elsewhere(void);
static int shared;
static int other;
static int total;
static int total_length;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;

static void* work(void* argument)
{
    int step = argument != NULL ? *(int*)argument : 1;
    elsewhere();
    pthread_mutex_lock(&guard);
    total += 1;
    pthread_mutex_unlock(&guard);
    shared += step;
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
    pthread_create(&one->thread, NULL, work, &other);
    pthread_create(&one->second, NULL, rest, NULL);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
    pthread_join(one->second, NULL);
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
    strcpy(task->text, "worker");
    task->count = 0;
    task->seen = 0;
    task->waiting.next = &task->waiting;
    task->waiting.previous = &task->waiting;
    phases(task);
    int result = 0;
    result += task->count;
    free(task);
    return result;
}
