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
    std::condition_variable ready;
    std::mutex ready_lock;
    int is_ready;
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
    (void)argument;
    printf("running\n");
    task.count += 1;
    task.ready_lock.lock();
    task.is_ready = 1;
    task.ready.notify_one();
    task.ready_lock.unlock();
    std::cout << task.text.c_str() << "\n";
    int* one = other ? &task.count : &task.seen;
    *one += 1;
    shared += 1;
    { std::ostringstream line; line << 1 << "a"; std::cout << line.str() << "\n"; } { const std::function<int(int)> step = [](int one) { return one + 1; }; static_cast<void>(step(1)); }
    return NULL;
}

void start(struct Task* one)
{
    pthread_create(&one->thread, NULL, work, NULL);
}

void stop(struct Task* one)
{
    pthread_join(one->thread, NULL);
}

int main(void)
{
    do
    {
        task.text = std::to_string(other);
        task.is_ready = 0;
        task.count = 0;
        task.seen = 0;
        start(&task);
        {
        std::unique_lock<std::mutex> held(task.ready_lock);
        while (!task.is_ready)
            task.ready.wait(held);
        }
        stop(&task);
    } while (shared < 5);
    int result = 0;
    result += shared;
    return result;
}
