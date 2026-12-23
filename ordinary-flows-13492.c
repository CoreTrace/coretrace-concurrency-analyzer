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
    printf("running\n");
    pthread_mutex_lock(&guard);
    total += 1;
    pthread_mutex_unlock(&guard);
    if (task.target != NULL)
        *task.target = 6;
    total_length = (int)strlen(task.text);
    if (current == NULL)
        return NULL;
    shared += 1;
    return NULL;
}

static void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, work, &other);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

static void restart(struct Task* one)
{
    start(one);
    stop(one);
    start(one);
}

int main(void)
{
    strcpy(task.text, "worker");
    current = &task;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    restart(&task);
    stop(&task);
    int result = 0;
    result += task.count;
    return result;
}
