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
    printf("running\n");
    if (task.target != NULL)
        *task.target = 6;
    task.ready_lock.lock();
    task.is_ready = 1;
    task.ready.notify_one();
    task.ready_lock.unlock();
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
    if (pthread_create(&one->thread, &attributes, work, NULL) != 0)
        abort();
    pthread_create(&one->second, NULL, rest, NULL);
}

static void stop(struct Task* one)
{
    pthread_t started = one->thread;
    pthread_join(started, NULL);
    pthread_join(one->second, NULL);
}

int main(void)
{
    int again = 1;
    while (again)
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
        again = shared < 5;
    }
    int result = 0;
    result += task.count;
    return result;
}
