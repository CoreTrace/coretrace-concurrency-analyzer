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
    struct timespec since;
};

void elsewhere(void);
struct Task task;
static struct Task* current;
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    int step = argument != NULL ? *(int*)argument : 1;
    task.count += 1;
    if (task.target != NULL)
        *task.target = 6;
    clock_gettime(CLOCK_MONOTONIC, &task.since);
    if (current == NULL)
        return NULL;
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

int main(void)
{
    current = &task;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    if (pthread_create(&task.thread, NULL, work, &other) != 0)
        abort();
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    pthread_join(task.thread, NULL);
    pthread_join(beside, NULL);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}
