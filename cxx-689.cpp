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
    std::condition_variable ready;
    std::mutex ready_lock;
    int is_ready;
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
    task.count += 1;
    if (task.target != NULL)
        *task.target = 6;
    {
    std::lock_guard<std::mutex> held(task.ready_lock);
    task.is_ready = 1;
    task.ready.notify_one();
    }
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
    task.is_ready = 0;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    if (pthread_create(&task.thread, NULL, work, NULL) != 0)
        abort();
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    {
    std::unique_lock<std::mutex> held(task.ready_lock);
    while (!task.is_ready)
        task.ready.wait(held);
    }
    pthread_join(task.thread, NULL);
    pthread_join(beside, NULL);
    int result = 0;
    result += shared;
    return result;
}

int main(void)
{
    return run() + run();
}
