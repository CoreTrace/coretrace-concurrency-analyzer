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
struct Task task;
static struct Task* current;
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
    shared += 1;
    return NULL;
}

int main(void)
{
    pthread_cond_init(&task.ready, NULL);
    pthread_mutex_init(&task.ready_lock, NULL);
    task.is_ready = 0;
    current = &task;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    pthread_create(&task.thread, NULL, work, &task);
    pthread_mutex_lock(&task.ready_lock);
    while (!task.is_ready)
        pthread_cond_wait(&task.ready, &task.ready_lock);
    pthread_mutex_unlock(&task.ready_lock);
    pthread_join(task.thread, NULL);
    int result = 0;
    result += task.count;
    return result;
}
