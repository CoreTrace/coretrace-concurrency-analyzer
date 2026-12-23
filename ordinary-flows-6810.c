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
    pthread_cond_t ready;
    pthread_mutex_t ready_lock;
    int is_ready;
    pthread_t thread;
};

void elsewhere(void);
static struct Task task;
static int shared;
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
    if (pthread_create(&one->thread, NULL, work, one) != 0)
        abort();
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
    int again = 1;
    while (again)
    {
        memset(&task, 0, sizeof *(&task));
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
        again = shared < 5;
    }
    int result = 0;
    result += task.count;
    return result;
}
