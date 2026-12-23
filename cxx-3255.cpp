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
    struct Link waiting;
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
    shared += 1;
    { const auto both = std::make_shared<std::pair<int, std::string>>(1, "a"); std::cout << both->second << "\n"; }
    return NULL;
}

static int apart;
static void* rest(void* argument)
{
    (void)argument;
    apart += 1;
    { const auto both = std::make_shared<std::pair<int, std::string>>(1, "a"); std::cout << both->second << "\n"; }
    return NULL;
}

static void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, work, NULL);
}

static void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

int main(void)
{
    task.count = 0;
    task.seen = 0;
    task.waiting.next = &task.waiting;
    task.waiting.previous = &task.waiting;
    start(&task);
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    stop(&task);
    pthread_join(beside, NULL);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}
