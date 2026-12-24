// SPDX-License-Identifier: Apache-2.0
// main lists the task, whose class ends with bytes that only pad it. Through the reference the
// library gives, whose size leaves these out, the writer puts the identifier of idle in its own
// handle, under the lock main reads it with: main's join may wait for idle while the writer still
// runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <functional>
#include <pthread.h>
#include <vector>

struct Named
{
    virtual ~Named() = default;
    int kind = 0;
};

struct Task : Named
{
    pthread_t thread{};
    int count = 0;
};

static Task task;
static std::vector<std::reference_wrapper<Task>> tasks;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    pthread_mutex_lock(&guard);
    tasks.front().get().thread = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return argument;
}

int main()
{
    tasks.push_back(task);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
