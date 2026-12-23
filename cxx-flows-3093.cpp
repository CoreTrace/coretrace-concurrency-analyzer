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
    {
    std::lock_guard<std::mutex> held(guard);
    total += 1;
    }
    if (task->waiting.next != &task->waiting)
        return NULL;
    int* one = other ? &task->count : &task->seen;
    *one += 1;
    shared += 1;
    { std::cout << "done " << 1 << std::endl; }
    return NULL;
}

static int beside_count;
static void* beside_work(void* argument)
{
    (void)argument;
    beside_count += 1;
    { std::cout << "done " << 1 << std::endl; }
    return NULL;
}

static void start(struct Task* one)
{
    if (pthread_create(&one->thread, NULL, work, one) != 0)
        abort();
}

static void stop(struct Task* one)
{
    pthread_t started = one->thread;
    pthread_join(started, NULL);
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
    for (;;)
    {
        current = holder;
        holder->count = 0;
        holder->seen = 0;
        holder->waiting.next = &holder->waiting;
        holder->waiting.previous = &holder->waiting;
        serve(holder);
        if (shared > 5)
            break;
    }
    int result = 0;
    result += holder->count;
    return result;
}
