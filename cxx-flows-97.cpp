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
    pthread_t thread;
    int seen;
    int* target;
    std::condition_variable ready;
    std::mutex ready_lock;
    int is_ready;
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
    task->count = 2;
    task->seen = task->count + 1;
    if (task->target != NULL)
        *task->target = 6;
    task->ready_lock.lock();
    task->is_ready = 1;
    task->ready.notify_one();
    task->ready_lock.unlock();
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
    if (pthread_create(&one->thread, NULL, work, one) != 0)
        abort();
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
    struct Task task;
    task.is_ready = 0;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    serve(&task);
    elsewhere();
    {
    std::unique_lock<std::mutex> held(task.ready_lock);
    while (!task.is_ready)
        task.ready.wait(held);
    }
    int result = 0;
    result += shared;
    return result;
}
