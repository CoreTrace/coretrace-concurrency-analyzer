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
    if (task.waiting.next != &task.waiting)
        return NULL;
    memcpy(task.buffer, "worker", 7);
    shared += 1;
    { const std::function<int(int)> step = [](int one) { return one + 1; }; static_cast<void>(step(1)); }
    return NULL;
}

int main(void)
{
    task.count = 0;
    task.seen = 0;
    task.waiting.next = &task.waiting;
    task.waiting.previous = &task.waiting;
    pthread_create(&task.thread, NULL, work, NULL);
    pthread_join(task.thread, NULL);
    int result = 0;
    result += task.count;
    return result;
}
