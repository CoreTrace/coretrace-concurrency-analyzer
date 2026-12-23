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
    pthread_cond_t ready;
    pthread_mutex_t ready_lock;
    int is_ready;
};

void elsewhere(void);
static struct Task storage;
static struct Task* const holder = &storage;
static struct Task* current;
static int shared;
static int other;
static int total;
static int total_length;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;

static void* work(void* argument)
{
    struct Task* task = argument;
    elsewhere();
    pthread_mutex_lock(&guard);
    total += 1;
    pthread_mutex_unlock(&guard);
    if (task->target != NULL)
        *task->target = 6;
    pthread_mutex_lock(&task->ready_lock);
    task->is_ready = 1;
    pthread_cond_signal(&task->ready);
    pthread_mutex_unlock(&task->ready_lock);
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
    for (int round = 0; round < 3; ++round)
    {
        pthread_cond_init(&holder->ready, NULL);
        pthread_mutex_init(&holder->ready_lock, NULL);
        holder->is_ready = 0;
        current = holder;
        holder->count = 0;
        holder->seen = 0;
        holder->target = NULL;
        serve(holder);
        pthread_mutex_lock(&holder->ready_lock);
        while (!holder->is_ready)
            pthread_cond_wait(&holder->ready, &holder->ready_lock);
        pthread_mutex_unlock(&holder->ready_lock);
    }
    int result = 0;
    result += shared;
    result += holder->count;
    return result;
}
