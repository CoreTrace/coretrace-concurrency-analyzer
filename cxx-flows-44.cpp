#include <condition_variable>
#include <mutex>
#include <pthread.h>
#include <stdio.h>
#include <string>
#include <stdlib.h>
#include <string.h>
#include <time.h>

struct Link { struct Link* next; struct Link* previous; };
struct Task
{
    int count;
    int seen;
    int* target;
    struct { int a; int b; } inner;
    std::string text;
    pthread_t thread;
};

void elsewhere(void);
static struct Task storage;
static struct Task* const holder = &storage;
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    int step = argument != NULL ? *(int*)argument : 1;
    storage.inner.b = 4;
    if (storage.target != NULL)
        *storage.target = 6;
    total_length = (int)storage.text.size();
    shared += step;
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
    pthread_create(&one->thread, NULL, work, &other);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

int main(void)
{
    holder->text = "worker";
    holder->count = 0;
    holder->seen = 0;
    holder->target = NULL;
    start(holder);
    stop(holder);
    start(holder);
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    stop(holder);
    pthread_join(beside, NULL);
    int result = 0;
    result += holder->count;
    return result;
}
