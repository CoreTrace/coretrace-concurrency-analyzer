// SPDX-License-Identifier: Apache-2.0
// main has the library fill an array with the address of the task, through a view: no call shows
// that array where the address goes. Through its first element, the writer puts the identifier of
// idle in its own handle, under the lock main reads it with. main's join may wait for idle while
// the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <algorithm>
#include <pthread.h>
#include <span>
#include <string>

struct Task
{
    int count = 0;
    std::string text = "a";
    pthread_t thread{};
};

static Task task;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static Task* slots[2];
static int shared;

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    static_cast<void>(argument);
    pthread_mutex_lock(&guard);
    slots[0]->thread = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return nullptr;
}

int main()
{
    const std::span<Task*> view(slots);
    std::fill(view.begin(), view.end(), &task);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
