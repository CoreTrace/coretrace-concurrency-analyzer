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
    int count;
    int seen;
    int* target;
    std::condition_variable ready;
    std::mutex ready_lock;
    int is_ready;
    char buffer[16];
    int slots[4];
};

void elsewhere(void);
static struct Task storage;
static struct Task* const holder = &storage;
static struct Task* current;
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
    if (task->target != NULL)
        *task->target = 6;
    {
    std::lock_guard<std::mutex> held(task->ready_lock);
    task->is_ready = 1;
    task->ready.notify_one();
    }
    memcpy(task->buffer, "worker", 7);
    shared += 1;
    { std::map<std::string, int> seen; seen["a"] += 1; std::cout << seen.size() << "\n"; }
    return NULL;
}

static int apart;
static void* rest(void* argument)
{
    (void)argument;
    apart += 1;
    { std::map<std::string, int> seen; seen["a"] += 1; std::cout << seen.size() << "\n"; }
    return NULL;
}

static int beside_count;
static void* beside_work(void* argument)
{
    (void)argument;
    beside_count += 1;
    { std::map<std::string, int> seen; seen["a"] += 1; std::cout << seen.size() << "\n"; }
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
    holder->is_ready = 0;
    current = holder;
    holder->count = 0;
    holder->seen = 0;
    holder->target = NULL;
    serve(holder);
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    elsewhere();
    {
    std::unique_lock<std::mutex> held(holder->ready_lock);
    while (!holder->is_ready)
        holder->ready.wait(held);
    }
    pthread_join(beside, NULL);
    int result = 0;
    result += shared;
    return result;
}
