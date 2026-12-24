// SPDX-License-Identifier: Apache-2.0
// The writer has std::call_once run a function on the task, which it hands apart from that
// function. The function puts the identifier of idle in the handle of the task, under the lock main
// reads it with: main's join may wait for idle while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <mutex>
#include <pthread.h>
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
static std::once_flag once;

static void change(Task* one)
{
    one->thread = spare;
}

static int shared;

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    static_cast<void>(argument);
    pthread_mutex_lock(&guard);
    std::call_once(once, change, &task);
    pthread_mutex_unlock(&guard);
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
