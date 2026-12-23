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
    std::string text;
    std::condition_variable ready;
    std::mutex ready_lock;
    int is_ready;
    pthread_t thread;
};

void elsewhere(void);
static struct Task task;
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    (void)argument;
    {
    std::lock_guard<std::mutex> held(guard);
    total += 1;
    }
    if (task.target != NULL)
        *task.target = 6;
    {
    std::lock_guard<std::mutex> held(task.ready_lock);
    task.is_ready = 1;
    task.ready.notify_one();
    }
    printf("%s\n", task.text.c_str());
    shared += 1;
    return NULL;
}

void start(struct Task* one)
{
    if (pthread_create(&one->thread, NULL, work, &other) != 0)
        abort();
}

void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

int main(void)
{
    task.text = std::to_string(other);
    task.is_ready = 0;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    start(&task);
    elsewhere();
    {
    std::unique_lock<std::mutex> held(task.ready_lock);
    while (!task.is_ready)
        task.ready.wait(held);
    }
    stop(&task);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}
