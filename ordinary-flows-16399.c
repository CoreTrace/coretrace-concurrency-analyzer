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
    struct { int a; int b; } inner;
    char text[16];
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
    task->inner.b = 4;
    if (task->target != NULL)
        *task->target = 6;
    printf("%s\n", task->text);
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
    snprintf(holder->text, sizeof holder->text, "%d", other);
    current = holder;
    holder->count = 0;
    holder->seen = 0;
    holder->target = NULL;
    serve(holder);
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    pthread_join(beside, NULL);
    int result = 0;
    result += shared;
    result += holder->count;
    return result;
}
