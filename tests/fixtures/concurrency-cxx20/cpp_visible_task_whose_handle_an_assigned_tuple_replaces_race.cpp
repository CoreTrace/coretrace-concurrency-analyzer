// SPDX-License-Identifier: Apache-2.0
// Other units may name the task. The writer assigns a tuple, which assigns a class of the program:
// that one puts the identifier of idle in the handle of the writer, under the lock main reads it
// with: main's join may wait for idle while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <pthread.h>
#include <tuple>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

Task task;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static int shared;

struct Replacing
{
    Replacing& operator=(int number)
    {
        task.thread = spare;
        task.count = number;
        return *this;
    }
};

static Replacing first;
static int second;

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    pthread_mutex_lock(&guard);
    std::tie(first, second) = std::make_tuple(1, 2);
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
