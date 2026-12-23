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
    int* target;
    struct { int a; int b; } inner;
    char text[16];
    pthread_cond_t ready;
    pthread_mutex_t ready_lock;
    int is_ready;
    pthread_t second;
};

void elsewhere(void);
struct Task task;
static int shared;
static int other;
static int total;
static int total_length;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;

static void* work(void* argument)
{
    struct Task* task = argument;
    task->inner.b = 4;
    if (task->target != NULL)
        *task->target = 6;
    pthread_mutex_lock(&task->ready_lock);
    task->is_ready = 1;
    pthread_cond_signal(&task->ready);
    pthread_mutex_unlock(&task->ready_lock);
    total_length = (int)strlen(task->text);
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
    if (pthread_create(&one->thread, NULL, work, one) != 0)
        abort();
    pthread_create(&one->second, NULL, rest, NULL);
}

static void stop(struct Task* one)
{
    pthread_t started = one->thread;
    pthread_join(started, NULL);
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
    for (int round = 0; round < 3; ++round)
    {
        strcpy(task.text, "worker");
        pthread_cond_init(&task.ready, NULL);
        pthread_mutex_init(&task.ready_lock, NULL);
        task.is_ready = 0;
        task.count = 0;
        task.seen = 0;
        task.target = NULL;
        serve(&task);
        pthread_mutex_lock(&task.ready_lock);
        while (!task.is_ready)
            pthread_cond_wait(&task.ready, &task.ready_lock);
        pthread_mutex_unlock(&task.ready_lock);
    }
    int result = 0;
    result += shared;
    return result;
}
