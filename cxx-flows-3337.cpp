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
    int* target;
    std::string text;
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
    int step = argument != NULL ? *(int*)argument : 1;
    {
    std::lock_guard<std::mutex> held(guard);
    total += 1;
    }
    if (task.target != NULL)
        *task.target = 6;
    total_length = (int)task.text.size();
    shared += step;
    { std::map<std::string, int> seen; seen["a"] += 1; std::cout << seen.size() << "\n"; }
    return NULL;
}

static void start(struct Task* one)
{
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_create(&one->thread, &attributes, work, &other);
}

static void stop(struct Task* one)
{
    pthread_t started = one->thread;
    pthread_join(started, NULL);
}

static void launch(struct Task* one)
{
    start(one);
}

int main(void)
{
    for (;;)
    {
        task.text = "worker";
        task.count = 0;
        task.seen = 0;
        task.target = NULL;
        launch(&task);
        stop(&task);
        if (shared > 5)
            break;
    }
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}
