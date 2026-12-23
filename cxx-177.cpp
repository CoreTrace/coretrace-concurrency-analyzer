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
    std::string text;
};

void elsewhere(void);
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    (void)argument;
    elsewhere();
    guard.lock();
    total += 1;
    guard.unlock();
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
    pthread_t started = one->thread;
    pthread_join(started, NULL);
}

int main(void)
{
    struct Task task;
    task.text = std::to_string(other);
    task.count = 0;
    task.seen = 0;
    start(&task);
    stop(&task);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}
