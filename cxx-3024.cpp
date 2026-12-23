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
    struct Link waiting;
    std::condition_variable ready;
    std::mutex ready_lock;
    int is_ready;
    char buffer[16];
    int slots[4];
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
    if (task.waiting.next != &task.waiting)
        return NULL;
    {
    std::lock_guard<std::mutex> held(task.ready_lock);
    task.is_ready = 1;
    task.ready.notify_one();
    }
    char* at = task.buffer;
    for (int i = 0; i < 15; ++i)
        *at++ = 1;
    shared += 1;
    { std::queue<int> jobs; jobs.push(1); while (!jobs.empty()) jobs.pop(); } { std::unordered_map<int, int> table; table.emplace(1, 2); for (const auto& [key, value] : table) std::cout << key + value << "\n"; }
    return NULL;
}

static int apart;
static void* rest(void* argument)
{
    (void)argument;
    apart += 1;
    { std::queue<int> jobs; jobs.push(1); while (!jobs.empty()) jobs.pop(); } { std::unordered_map<int, int> table; table.emplace(1, 2); for (const auto& [key, value] : table) std::cout << key + value << "\n"; }
    return NULL;
}

int main(void)
{
    task.is_ready = 0;
    task.count = 0;
    task.seen = 0;
    task.waiting.next = &task.waiting;
    task.waiting.previous = &task.waiting;
    if (pthread_create(&task.thread, NULL, work, NULL) != 0)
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
    return result;
}
