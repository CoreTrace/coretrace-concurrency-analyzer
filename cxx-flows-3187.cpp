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
};

void elsewhere(void);
static int shared[3];
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    struct Task* task = static_cast<struct Task*>(argument);
    elsewhere();
    if (task->self == NULL)
        return NULL;
    char* at = task->buffer;
    for (int i = 0; i < 15; ++i)
        *at++ = 1;
    shared[task->seen] = 1;
    { std::map<std::string, int> seen; seen["a"] += 1; std::cout << seen.size() << "\n"; } { std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
    return NULL;
}

static int beside_count;
static void* beside_work(void* argument)
{
    (void)argument;
    beside_count += 1;
    { std::map<std::string, int> seen; seen["a"] += 1; std::cout << seen.size() << "\n"; } { std::this_thread::sleep_for(std::chrono::milliseconds(1)); }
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
    struct Task tasks[3];
    for (int i = 0; i < 3; ++i)
    {
        tasks[i].count = 0;
        tasks[i].seen = i;
        tasks[i].self = &tasks[i];
        serve(&tasks[i]);
    }
    int result = 0;
    for (int i = 0; i < 3; ++i)
        result += shared[i];
    return result;
}
