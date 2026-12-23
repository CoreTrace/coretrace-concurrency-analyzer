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
    struct Task* self;
    struct { int a; int b; } inner;
    char buffer[16];
    int slots[4];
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
    task->inner.b = 4;
    if (task->self == NULL)
        return NULL;
    memcpy(task->buffer, "worker", 7);
    shared += 1;
    { std::string word = "a"; word += "b"; word.append(3, word[0]); std::cout << word.substr(1) << "\n"; }
    return NULL;
}

static int apart;
static void* rest(void* argument)
{
    (void)argument;
    apart += 1;
    { std::string word = "a"; word += "b"; word.append(3, word[0]); std::cout << word.substr(1) << "\n"; }
    return NULL;
}

static int run(void)
{
    task.count = 0;
    task.seen = 0;
    task.self = &task;
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    if (pthread_create(&task.thread, &attributes, work, &task) != 0)
        abort();
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    pthread_join(task.thread, NULL);
    pthread_join(beside, NULL);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}

int main(void)
{
    return run() + run();
}
