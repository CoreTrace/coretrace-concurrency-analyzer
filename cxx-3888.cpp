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
    pthread_t second;
    int count;
    int seen;
    int* target;
    char text[16];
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
    int step = argument != NULL ? *(int*)argument : 1;
    printf("running\n");
    task.count = 2;
    task.seen = task.count + 1;
    if (task.target != NULL)
        *task.target = 6;
    printf("%s\n", task.text);
    if (current == NULL)
        return NULL;
    memcpy(task.buffer, "worker", 7);
    shared += step;
    { const std::function<int(int)> step = [](int one) { return one + 1; }; static_cast<void>(step(1)); }
    return NULL;
}

static int apart;
static void* rest(void* argument)
{
    (void)argument;
    apart += 1;
    { const std::function<int(int)> step = [](int one) { return one + 1; }; static_cast<void>(step(1)); }
    return NULL;
}

static int run(void)
{
    snprintf(task.text, sizeof task.text, "%d", other);
    current = &task;
    task.count = 0;
    task.seen = 0;
    task.target = NULL;
    pthread_create(&task.thread, NULL, work, &other);
    pthread_create(&task.second, NULL, rest, NULL);
    pthread_t started = task.thread;
    pthread_join(started, NULL);
    pthread_join(task.second, NULL);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}

int main(void)
{
    return run() + run();
}
