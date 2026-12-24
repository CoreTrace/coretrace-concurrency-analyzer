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
    pthread_t thread;
    int seen;
    int* target;
    std::string text;
    std::condition_variable ready;
    std::mutex ready_lock;
    int is_ready;
    char buffer[16];
    int slots[4];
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
    int step = argument != NULL ? *(int*)argument : 1;
    task.count += 1;
    if (task.target != NULL)
        *task.target = 6;
    task.ready_lock.lock();
    task.is_ready = 1;
    task.ready.notify_one();
    task.ready_lock.unlock();
    total_length = (int)task.text.size();
    int* one = other ? &task.count : &task.seen;
    *one += 1;
    shared += step;
    { const auto both = std::make_shared<std::pair<int, std::string>>(1, "a"); std::cout << both->second << "\n"; } { std::queue<int> jobs; jobs.push(1); while (!jobs.empty()) jobs.pop(); }
    return NULL;
}

static int apart;
static void* rest(void* argument)
{
    (void)argument;
    apart += 1;
    { const auto both = std::make_shared<std::pair<int, std::string>>(1, "a"); std::cout << both->second << "\n"; } { std::queue<int> jobs; jobs.push(1); while (!jobs.empty()) jobs.pop(); }
    return NULL;
}

static int beside_count;
static void* beside_work(void* argument)
{
    (void)argument;
    beside_count += 1;
    { const auto both = std::make_shared<std::pair<int, std::string>>(1, "a"); std::cout << both->second << "\n"; } { std::queue<int> jobs; jobs.push(1); while (!jobs.empty()) jobs.pop(); }
    return NULL;
}

static void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, work, &other);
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
    task.text = "worker";
    task.is_ready = 0;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    serve(&task);
    {
    std::unique_lock<std::mutex> held(task.ready_lock);
    while (!task.is_ready)
        task.ready.wait(held);
    }
    int result = 0;
    result += shared;
    return result;
}
