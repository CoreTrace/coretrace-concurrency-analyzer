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
    std::condition_variable ready;
    std::mutex ready_lock;
    int is_ready;
    pthread_t thread;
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
    task.ready_lock.lock();
    task.is_ready = 1;
    task.ready.notify_one();
    task.ready_lock.unlock();
    shared += 1;
    return NULL;
}

int main(void)
{
    task.is_ready = 0;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    pthread_create(&task.thread, NULL, work, &other);
    {
    std::unique_lock<std::mutex> held(task.ready_lock);
    while (!task.is_ready)
        task.ready.wait(held);
    }
    pthread_join(task.thread, NULL);
    int result = 0;
    result += task.count;
    return result;
}
