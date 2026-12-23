// SPDX-License-Identifier: Apache-2.0
// main keeps a view of the writer's handle. Through it, the writer has the library put the
// identifier of idle in that handle, under the lock main reads it with: the library writes where a
// view leads, which the call does not show. main's join may wait for idle while the writer still
// runs (#241, #267).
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
static std::span<pthread_t> handles;
static int shared;

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    static_cast<void>(argument);
    pthread_mutex_lock(&guard);
    std::fill(handles.begin(), handles.end(), spare);
    pthread_mutex_unlock(&guard);
    shared += 1;
    return nullptr;
}

int main()
{
    handles = std::span<pthread_t>(&task.thread, 1);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
