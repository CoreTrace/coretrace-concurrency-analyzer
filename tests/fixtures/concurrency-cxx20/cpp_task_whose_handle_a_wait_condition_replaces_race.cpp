// SPDX-License-Identifier: Apache-2.0
// The writer waits on a condition until a lambda holds, which the library calls: that one puts the
// identifier of idle in the writer's handle. It does so under the lock main reads the handle with:
// main's join may wait for idle while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <condition_variable>
#include <mutex>
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

static Task task;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

static void* idle(void* argument)
{
    return argument;
}

static std::mutex lock;
static std::condition_variable ready;

static void* writer(void* argument)
{
    static_cast<void>(argument);
    std::unique_lock<std::mutex> held(lock);
    ready.wait(held,
               []
               {
                   pthread_mutex_lock(&guard);
                   task.thread = spare;
                   pthread_mutex_unlock(&guard);
                   return true;
               });
    shared += 1;
    return nullptr;
}

int main()
{
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
