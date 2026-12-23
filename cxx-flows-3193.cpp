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
    std::string name;
    char label[8];
    char buffer[16];
    int slots[4];
    pthread_t thread;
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
    task.count = 2;
    task.seen = task.count + 1;
    printf("%s\n", task.name.c_str());
    if (current == NULL)
        return NULL;
    char* at = task.buffer;
    for (int i = 0; i < 15; ++i)
        *at++ = 1;
    shared += step;
    { std::string word = "a"; word += "b"; word.append(3, word[0]); std::cout << word.substr(1) << "\n"; } { std::vector<int> some{3, 1, 2}; std::sort(some.begin(), some.end()); std::cout << some.front() << "\n"; }
    return NULL;
}

static int run(void)
{
    current = &task;
    task.count = 0;
    task.seen = 0;
    task.name = "worker";
    task.label[0] = 0;
    if (pthread_create(&task.thread, NULL, work, &other) != 0)
        abort();
    pthread_join(task.thread, NULL);
    int result = 0;
    result += shared;
    result += task.count;
    return result;
}

int main(void)
{
    return run() + run();
}
