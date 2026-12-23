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
    const char* name;
    char label[8];
    pthread_cond_t ready;
    pthread_mutex_t ready_lock;
    int is_ready;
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
    elsewhere();
    pthread_mutex_lock(&task->ready_lock);
    task->is_ready = 1;
    pthread_cond_signal(&task->ready);
    pthread_mutex_unlock(&task->ready_lock);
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
    pthread_create(&one->thread, NULL, work, one);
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
    memset(task, 0, sizeof *(task));
    pthread_cond_init(&task->ready, NULL);
    pthread_mutex_init(&task->ready_lock, NULL);
    task->is_ready = 0;
    task->count = 0;
    task->seen = 0;
    task->name = "worker";
    task->label[0] = 0;
    serve(task);
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    pthread_mutex_lock(&task->ready_lock);
    while (!task->is_ready)
        pthread_cond_wait(&task->ready, &task->ready_lock);
    pthread_mutex_unlock(&task->ready_lock);
    pthread_join(beside, NULL);
    int result = 0;
    result += task->count;
    free(task);
    return result;
}
