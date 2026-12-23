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
    std::string text;
    std::condition_variable ready;
    std::mutex ready_lock;
    int is_ready;
    pthread_t thread;
};

void elsewhere(void);
static struct Task task;
static struct Task* current;
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    (void)argument;
    elsewhere();
    task.count = 2;
    task.seen = task.count + 1;
    task.ready_lock.lock();
    task.is_ready = 1;
    task.ready.notify_one();
    task.ready_lock.unlock();
    printf("%s\n", task.text.c_str());
    if (current == NULL)
        return NULL;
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
    task.text = std::to_string(other);
    task.is_ready = 0;
    current = &task;
    task.count = 0;
    task.seen = 0;
    if (pthread_create(&task.thread, NULL, work, &other) != 0)
        abort();
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    {
    std::unique_lock<std::mutex> held(task.ready_lock);
    while (!task.is_ready)
        task.ready.wait(held);
    }
    pthread_t started = task.thread;
    pthread_join(started, NULL);
    pthread_join(beside, NULL);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}

int main(void)
{
    return run();
}
