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
    struct Link waiting;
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
    int step = argument != NULL ? *(int*)argument : 1;
    if (task.waiting.next != &task.waiting)
        return NULL;
    shared += step;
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
    pthread_create(&one->thread, NULL, work, &other);
    pthread_create(&one->second, NULL, rest, NULL);
}

int main(void)
{
    for (;;)
    {
        task.count = 0;
        task.seen = 0;
        task.waiting.next = &task.waiting;
        task.waiting.previous = &task.waiting;
        start(&task);
        pthread_join(task.thread, NULL);
        pthread_join(task.second, NULL);
        if (shared > 5)
            break;
    }
    int result = 0;
    result += shared;
    return result;
}
