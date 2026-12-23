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
    struct Link waiting;
    struct { int a; int b; } inner;
    struct timespec since;
    pthread_cond_t ready;
    pthread_mutex_t ready_lock;
    int is_ready;
    char buffer[16];
    int slots[4];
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
    task->inner.b = 4;
    if (task->waiting.next != &task->waiting)
        return NULL;
    pthread_mutex_lock(&task->ready_lock);
    task->is_ready = 1;
    pthread_cond_signal(&task->ready);
    pthread_mutex_unlock(&task->ready_lock);
    clock_gettime(CLOCK_MONOTONIC, &task->since);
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
    if (pthread_create(&one->thread, &attributes, work, one) != 0)
        abort();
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
    struct Task* task = malloc(sizeof *task);
    if (task == NULL)
        return 1;
    for (;;)
    {
        pthread_cond_init(&task->ready, NULL);
        pthread_mutex_init(&task->ready_lock, NULL);
        task->is_ready = 0;
        task->count = 0;
        task->seen = 0;
        task->waiting.next = &task->waiting;
        task->waiting.previous = &task->waiting;
        serve(task);
        pthread_mutex_lock(&task->ready_lock);
        while (!task->is_ready)
            pthread_cond_wait(&task->ready, &task->ready_lock);
        pthread_mutex_unlock(&task->ready_lock);
        if (shared > 5)
            break;
    }
    int result = 0;
    result += shared;
    result += task->count;
    free(task);
    return result;
}
