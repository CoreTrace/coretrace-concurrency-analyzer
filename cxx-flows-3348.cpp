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
    pthread_t thread;
    int count;
    int seen;
    int* target;
    struct { int a; int b; } inner;
    std::condition_variable ready;
    std::mutex ready_lock;
    int is_ready;
    char buffer[16];
    int slots[4];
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
    printf("running\n");
    task->inner.b = 4;
    if (task->target != NULL)
        *task->target = 6;
    {
    std::lock_guard<std::mutex> held(task->ready_lock);
    task->is_ready = 1;
    task->ready.notify_one();
    }
    int* one = other ? &task->count : &task->seen;
    *one += 1;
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
    if (pthread_create(&one->thread, NULL, work, one) != 0)
        abort();
}

static void stop(struct Task* one)
{
    pthread_t started = one->thread;
    pthread_join(started, NULL);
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
    struct Task task;
    task.is_ready = 0;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    serve(&task);
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    {
    std::unique_lock<std::mutex> held(task.ready_lock);
    while (!task.is_ready)
        task.ready.wait(held);
    }
    pthread_join(beside, NULL);
    int result = 0;
    result += shared;
    return result;
}
