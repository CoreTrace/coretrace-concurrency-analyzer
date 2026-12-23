#include <algorithm>
#include <chrono>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <queue>
#include <sstream>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>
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
    struct Task* self;
    char buffer[16];
    int slots[4];
    pthread_t thread;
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
    struct Task* task = static_cast<struct Task*>(argument);
    task->count = 2;
    task->seen = task->count + 1;
    if (task->self == NULL)
        return NULL;
    memcpy(task->buffer, "worker", 7);
    shared += 1;
    { std::this_thread::sleep_for(std::chrono::milliseconds(1)); } { const auto box = std::make_unique<int>(3); *box += 1; }
    return NULL;
}

static int apart;
static void* rest(void* argument)
{
    (void)argument;
    apart += 1;
    { std::this_thread::sleep_for(std::chrono::milliseconds(1)); } { const auto box = std::make_unique<int>(3); *box += 1; }
    return NULL;
}

static void start(struct Task* one)
{
    if (pthread_create(&one->thread, NULL, work, one) != 0)
        abort();
    pthread_create(&one->second, NULL, rest, NULL);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
    pthread_join(one->second, NULL);
}

int main(void)
{
    task.count = 0;
    task.seen = 0;
    task.self = &task;
    start(&task);
    stop(&task);
    int result = 0;
    result += shared;
    return result;
}
