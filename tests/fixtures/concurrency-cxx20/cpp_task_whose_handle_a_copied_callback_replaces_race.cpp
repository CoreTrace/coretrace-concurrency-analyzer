// SPDX-License-Identifier: Apache-2.0
// The writer copies the bytes of a pointer to a function over another, and has the library call
// what that one leads to: it puts the identifier of idle in the handle of the writer, under the
// lock main reads it with: main's join may wait for idle while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <cstring>
#include <functional>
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

static void count()
{
    task.count += 1;
}

static void change()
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
    void (*const next)() = change;
    void (*step)() = count;
    std::memcpy(&step, &next, sizeof step);
    std::invoke(step);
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
