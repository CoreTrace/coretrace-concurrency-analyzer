// SPDX-License-Identifier: Apache-2.0
// main lists the task, then has the library make a list of its bases that hold a handle out of that
// one: the library converts the address, to where that base lies in the task. Through its first
// element, the writer puts the identifier of idle in its own handle, under the lock main reads it
// with: main's join may wait for idle while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <pthread.h>
#include <string>
#include <vector>

struct Count
{
    int count = 0;
};

struct Runner
{
    pthread_t thread{};
};

struct Task : Count, Runner
{
    std::string text = "a";
};

static Task task;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static std::vector<Task*> tasks;
static std::vector<Runner*> runners;
static int shared;

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    static_cast<void>(argument);
    pthread_mutex_lock(&guard);
    runners.front()->thread = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return nullptr;
}

int main()
{
    tasks.push_back(&task);
    runners.assign(tasks.begin(), tasks.end());
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
