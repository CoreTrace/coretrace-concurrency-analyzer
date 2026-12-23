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
    task.count += 1;
    if (task.target != NULL)
        *task.target = 6;
    printf("%s\n", task.text);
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

static void start(struct Task* one)
{
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_create(&one->thread, &attributes, work, &other);
    pthread_create(&one->second, NULL, rest, NULL);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
    pthread_join(one->second, NULL);
}

static void launch(struct Task* one)
{
    start(one);
}

int main(void)
{
    do
    {
        snprintf(task.text, sizeof task.text, "%d", other);
        current = &task;
        task.count = 0;
        task.seen = 0;
        task.target = NULL;
        launch(&task);
        stop(&task);
    } while (shared < 5);
    int result = 0;
    result += task.count;
    return result;
}
