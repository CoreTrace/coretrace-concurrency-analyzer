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
    char text[16];
    pthread_cond_t ready;
    pthread_mutex_t ready_lock;
    int is_ready;
    char buffer[16];
    int slots[4];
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
    struct Task* handed = argument;
    (void)handed;
    task.count += 1;
    if (task.target != NULL)
        *task.target = 6;
    pthread_mutex_lock(&task.ready_lock);
    task.is_ready = 1;
    pthread_cond_signal(&task.ready);
    pthread_mutex_unlock(&task.ready_lock);
    printf("%s\n", task.text);
    char* at = task.buffer;
    for (int i = 0; i < 15; ++i)
        *at++ = 1;
    shared += 1;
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

int main(void)
{
    for (int round = 0; round < 3; ++round)
    {
        snprintf(task.text, sizeof task.text, "%d", other);
        pthread_cond_init(&task.ready, NULL);
        pthread_mutex_init(&task.ready_lock, NULL);
        task.is_ready = 0;
        task.count = 0;
        task.seen = 0;
        task.target = NULL;
        start(&task);
        pthread_mutex_lock(&task.ready_lock);
        while (!task.is_ready)
            pthread_cond_wait(&task.ready, &task.ready_lock);
        pthread_mutex_unlock(&task.ready_lock);
        stop(&task);
    }
    int result = 0;
    result += task.count;
    return result;
}
