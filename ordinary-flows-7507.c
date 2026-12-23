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
    struct Link waiting;
    char text[16];
};

void elsewhere(void);
static struct Task tasks[3];
static int shared[3];
static int other;
static int total;
static int total_length;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;

static void* work(void* argument)
{
    struct Task* task = argument;
    pthread_mutex_lock(&guard);
    total += 1;
    pthread_mutex_unlock(&guard);
    if (task->waiting.next != &task->waiting)
        return NULL;
    total_length = (int)strlen(task->text);
    shared[task - tasks] = 1;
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
    pthread_create(&one->thread, NULL, work, one);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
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
    for (int i = 0; i < 3; ++i)
    {
        strcpy(tasks[i].text, "worker");
        tasks[i].count = 0;
        tasks[i].seen = 0;
        tasks[i].waiting.next = &tasks[i].waiting;
        tasks[i].waiting.previous = &tasks[i].waiting;
        serve(&tasks[i]);
    }
    elsewhere();
    int result = 0;
    for (int i = 0; i < 3; ++i)
        result += shared[i];
    return result;
}
