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
    char text[16];
    pthread_t thread;
    pthread_t second;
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
    task.count = 2;
    task.seen = task.count + 1;
    if (task.target != NULL)
        *task.target = 6;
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

static int run(void)
{
    strcpy(task.text, "worker");
    current = &task;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    if (pthread_create(&task.thread, NULL, work, &other) != 0)
        abort();
    pthread_create(&task.second, NULL, rest, NULL);
    pthread_t started = task.thread;
    pthread_join(started, NULL);
    pthread_join(task.second, NULL);
    int result = 0;
    result += task.count;
    return result;
}

int main(void)
{
    return run() + run();
}
