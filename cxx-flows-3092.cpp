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
    pthread_t thread;
    pthread_t second;
    int count;
    int seen;
    int* target;
    struct { int a; int b; } inner;
    std::string text;
    char buffer[16];
    int slots[4];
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
    struct Task* task = static_cast<struct Task*>(argument);
    elsewhere();
    task->inner.b = 4;
    if (task->target != NULL)
        *task->target = 6;
    printf("%s\n", task->text.c_str());
    int* one = other ? &task->count : &task->seen;
    *one += 1;
    shared += 1;
    { const auto box = std::make_unique<int>(3); *box += 1; } { const std::function<int(int)> step = [](int one) { return one + 1; }; static_cast<void>(step(1)); }
    return NULL;
}

static int apart;
static void* rest(void* argument)
{
    (void)argument;
    apart += 1;
    { const auto box = std::make_unique<int>(3); *box += 1; } { const std::function<int(int)> step = [](int one) { return one + 1; }; static_cast<void>(step(1)); }
    return NULL;
}

static int beside_count;
static void* beside_work(void* argument)
{
    (void)argument;
    beside_count += 1;
    { const auto box = std::make_unique<int>(3); *box += 1; } { const std::function<int(int)> step = [](int one) { return one + 1; }; static_cast<void>(step(1)); }
    return NULL;
}

static void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, work, one);
    pthread_create(&one->second, NULL, rest, NULL);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
    pthread_join(one->second, NULL);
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
    int again = 1;
    while (again)
    {
        task.text = std::to_string(other);
        task.count = 0;
        task.seen = 0;
        task.target = NULL;
        serve(&task);
        again = shared < 5;
    }
    int result = 0;
    result += shared;
    return result;
}
