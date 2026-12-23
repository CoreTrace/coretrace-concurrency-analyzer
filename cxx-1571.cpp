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
    struct Task* handed = static_cast<struct Task*>(argument);
    (void)handed;
    task.count += 1;
    if (task.target != NULL)
        *task.target = 6;
    task.ready_lock.lock();
    task.is_ready = 1;
    task.ready.notify_one();
    task.ready_lock.unlock();
    clock_gettime(CLOCK_MONOTONIC, &task.since);
    shared += 1;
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

int main(void)
{
    for (;;)
    {
        task.is_ready = 0;
        task.count = 0;
        task.seen = 0;
        task.target = NULL;
        start(&task);
        {
        std::unique_lock<std::mutex> held(task.ready_lock);
        while (!task.is_ready)
            task.ready.wait(held);
        }
        stop(&task);
        if (shared > 5)
            break;
    }
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}
