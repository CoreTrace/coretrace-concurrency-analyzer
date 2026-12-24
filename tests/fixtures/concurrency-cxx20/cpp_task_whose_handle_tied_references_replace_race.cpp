// SPDX-License-Identifier: Apache-2.0
// The writer ties its own handle and a count, and has the library give them the identifier of idle
// and a number at once, under the lock main reads the handle with: the library writes where the
// references it holds lead. main's join may wait for idle while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <pthread.h>
#include <string>
#include <tuple>

struct Task
{
    int count = 0;
    std::string text = "a";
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

static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    pthread_mutex_lock(&guard);
    std::tie(mine->thread, mine->count) = std::make_tuple(spare, 1);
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
