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
    std::string text;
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
    struct Task* handed = static_cast<struct Task*>(argument);
    (void)handed;
    task.count += 1;
    if (task.self == NULL)
        return NULL;
    printf("%s\n", task.text.c_str());
    memcpy(task.buffer, "worker", 7);
    shared += 1;
    { const auto box = std::make_unique<int>(3); *box += 1; }
    return NULL;
}

static void start(struct Task* one)
{
    if (pthread_create(&one->thread, NULL, work, one) != 0)
        abort();
}

int main(void)
{
    task.text = std::to_string(other);
    task.count = 0;
    task.seen = 0;
    task.self = &task;
    start(&task);
    pthread_t started = task.thread;
    pthread_join(started, NULL);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}
