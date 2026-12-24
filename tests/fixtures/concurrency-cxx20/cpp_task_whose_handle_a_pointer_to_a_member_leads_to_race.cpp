// SPDX-License-Identifier: Apache-2.0
// main lists the task. The writer hands the library the task that list gives back and a pointer to
// the member that holds the handle: the library gives the handle itself, where the writer puts the
// identifier of idle, under the lock main reads it with: main's join may wait for idle while the
// writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <functional>
#include <pthread.h>
#include <string>
#include <vector>

struct Task
{
    int count = 0;
    std::string text = "a";
    pthread_t thread{};
};

static Task task;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static std::vector<Task*> tasks;
static int shared;

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    static_cast<void>(argument);
    pthread_mutex_lock(&guard);
    std::invoke(&Task::thread, tasks.front()) = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return nullptr;
}

int main()
{
    tasks.push_back(&task);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
