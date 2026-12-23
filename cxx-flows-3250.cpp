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
    pthread_t thread;
    int count;
    int seen;
    struct Link waiting;
    char buffer[16];
    int slots[4];
};

void elsewhere(void);
struct Task task;
static struct Task* current;
static int shared;
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    (void)argument;
    {
    std::lock_guard<std::mutex> held(guard);
    total += 1;
    }
    if (task.waiting.next != &task.waiting)
        return NULL;
    if (current == NULL)
        return NULL;
    char* at = task.buffer;
    for (int i = 0; i < 15; ++i)
        *at++ = 1;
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
    current = &task;
    task.count = 0;
    task.seen = 0;
    task.waiting.next = &task.waiting;
    task.waiting.previous = &task.waiting;
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_create(&task.thread, &attributes, work, NULL);
    pthread_t beside;
    pthread_create(&beside, NULL, rest, NULL);
    pthread_join(task.thread, NULL);
    pthread_join(beside, NULL);
    int result = 0;
    result += task.count;
    return result;
}

int main(void)
{
    return run() + run();
}
