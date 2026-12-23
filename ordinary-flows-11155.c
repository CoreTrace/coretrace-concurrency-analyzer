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
    (void)argument;
    pthread_mutex_lock(&guard);
    total += 1;
    pthread_mutex_unlock(&guard);
    if (task.target != NULL)
        *task.target = 6;
    if (current == NULL)
        return NULL;
    shared += 1;
    return NULL;
}

static void start(struct Task* one)
{
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_create(&one->thread, &attributes, work, &other);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

static void launch(struct Task* one)
{
    start(one);
}

int main(void)
{
    current = &task;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    launch(&task);
    stop(&task);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}
