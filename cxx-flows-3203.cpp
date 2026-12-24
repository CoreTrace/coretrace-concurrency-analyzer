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
    std::string text;
    char buffer[16];
    int slots[4];
};

void elsewhere(void);
static int shared[3];
static int other;
static int total;
static int total_length;
static std::mutex guard;

static void* work(void* argument)
{
    struct Task* task = static_cast<struct Task*>(argument);
    printf("running\n");
    guard.lock();
    total += 1;
    guard.unlock();
    printf("%s\n", task->text.c_str());
    int* one = other ? &task->count : &task->seen;
    *one += 1;
    shared[task->seen] = 1;
    { std::vector<int> some{3, 1, 2}; std::sort(some.begin(), some.end()); std::cout << some.front() << "\n"; } { const auto both = std::make_shared<std::pair<int, std::string>>(1, "a"); std::cout << both->second << "\n"; }
    return NULL;
}

static int beside_count;
static void* beside_work(void* argument)
{
    (void)argument;
    beside_count += 1;
    { std::vector<int> some{3, 1, 2}; std::sort(some.begin(), some.end()); std::cout << some.front() << "\n"; } { const auto both = std::make_shared<std::pair<int, std::string>>(1, "a"); std::cout << both->second << "\n"; }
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
    struct Task tasks[3];
    for (int i = 0; i < 3; ++i)
    {
        tasks[i].text = std::to_string(other);
        tasks[i].count = 0;
        tasks[i].seen = i;
        serve(&tasks[i]);
    }
    int result = 0;
    for (int i = 0; i < 3; ++i)
        result += shared[i];
    return result;
}
