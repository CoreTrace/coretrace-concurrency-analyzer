#include <condition_variable>
#include <mutex>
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
    struct Link waiting;
    pthread_t thread;
};

void elsewhere(void);
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    struct Task* task = static_cast<struct Task*>(argument);
    elsewhere();
    task->count += 1;
    if (task->waiting.next != &task->waiting)
        return NULL;
    shared += 1;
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
    struct Task* task = new Task();
    if (task == NULL)
        return 1;
    task->count = 0;
    task->seen = 0;
    task->waiting.next = &task->waiting;
    task->waiting.previous = &task->waiting;
    serve(task);
    int result = 0;
    result += shared;
    result += task->count;
    delete task;
    return result;
}
