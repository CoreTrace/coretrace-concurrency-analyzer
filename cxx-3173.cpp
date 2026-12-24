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
    pthread_t thread;
    int seen;
    int* target;
    struct { int a; int b; } inner;
    char buffer[16];
    int slots[4];
    pthread_t second;
};

void elsewhere(void);
struct Task task;
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    (void)argument;
    task.inner.b = 4;
    if (task.target != NULL)
        *task.target = 6;
    char* at = task.buffer;
    for (int i = 0; i < 15; ++i)
        *at++ = 1;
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

int main(void)
{
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    pthread_create(&task.thread, NULL, work, NULL);
    pthread_create(&task.second, NULL, rest, NULL);
    pthread_join(task.thread, NULL);
    pthread_join(task.second, NULL);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}
