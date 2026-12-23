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
    char text[16];
    pthread_cond_t ready;
    pthread_mutex_t ready_lock;
    int is_ready;
};

void elsewhere(void);
struct Task task;
static struct Task* current;
static int shared;
static int other;
static int total;
static int total_length;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;

static void* work(void* argument)
{
    (void)argument;
    if (task.target != NULL)
        *task.target = 6;
    pthread_mutex_lock(&task.ready_lock);
    task.is_ready = 1;
    pthread_cond_signal(&task.ready);
    pthread_mutex_unlock(&task.ready_lock);
    total_length = (int)strlen(task.text);
    if (current == NULL)
        return NULL;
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

void start(struct Task* one)
{
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_create(&one->thread, &attributes, work, NULL);
}

void stop(struct Task* one)
{
    pthread_t started = one->thread;
    pthread_join(started, NULL);
}

int main(void)
{
    strcpy(task.text, "worker");
    pthread_cond_init(&task.ready, NULL);
    pthread_mutex_init(&task.ready_lock, NULL);
    task.is_ready = 0;
    current = &task;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    start(&task);
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    pthread_mutex_lock(&task.ready_lock);
    while (!task.is_ready)
        pthread_cond_wait(&task.ready, &task.ready_lock);
    pthread_mutex_unlock(&task.ready_lock);
    stop(&task);
    pthread_join(beside, NULL);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}
