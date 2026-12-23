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
    struct { int a; int b; } inner;
    std::condition_variable ready;
    std::mutex ready_lock;
    int is_ready;
    char buffer[16];
    int slots[4];
};

void elsewhere(void);
static struct Task storage;
static struct Task* const holder = &storage;
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    struct Task* task = static_cast<struct Task*>(argument);
    task->inner.b = 4;
    if (task->target != NULL)
        *task->target = 6;
    {
    std::lock_guard<std::mutex> held(task->ready_lock);
    task->is_ready = 1;
    task->ready.notify_one();
    }
    int* one = other ? &task->count : &task->seen;
    *one += 1;
    shared += 1;
    { const auto both = std::make_shared<std::pair<int, std::string>>(1, "a"); std::cout << both->second << "\n"; }
    return NULL;
}

static int beside_count;
static void* beside_work(void* argument)
{
    (void)argument;
    beside_count += 1;
    { const auto both = std::make_shared<std::pair<int, std::string>>(1, "a"); std::cout << both->second << "\n"; }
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
    do
    {
        holder->is_ready = 0;
        holder->count = 0;
        holder->seen = 0;
        holder->target = NULL;
        serve(holder);
        {
        std::unique_lock<std::mutex> held(holder->ready_lock);
        while (!holder->is_ready)
            holder->ready.wait(held);
        }
    } while (shared < 5);
    int result = 0;
    result += shared;
    return result;
}
