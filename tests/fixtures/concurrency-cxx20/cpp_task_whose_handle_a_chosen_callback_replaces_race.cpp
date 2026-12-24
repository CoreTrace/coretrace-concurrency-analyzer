// SPDX-License-Identifier: Apache-2.0
// The writer has the library call, for each number of a list, a function a variable leads to: that
// one puts the identifier of idle in the handle of the writer, under the lock main reads it with:
// main's join may wait for idle while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <algorithm>
#include <pthread.h>
#include <vector>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

static Task task;
static std::vector<int> numbers(1);
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void count(int number)
{
    task.count += number;
}

static void change(int)
{
    task.thread = spare;
}

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    pthread_mutex_lock(&guard);
    void (*step)(int) = numbers.empty() ? count : change;
    std::for_each(numbers.begin(), numbers.end(), step);
    pthread_mutex_unlock(&guard);
    shared += 1;
    return argument;
}

int main()
{
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
