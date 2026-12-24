// SPDX-License-Identifier: Apache-2.0
// A tuple refers to the handle of the task and to a number. The writer has the library swap it with
// a tuple that refers to the identifier of idle and to another number: what they refer to is
// swapped, under the lock main reads the handle with: main's join may wait for idle while the
// writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <pthread.h>
#include <tuple>
#include <utility>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

static Task task;
static int first;
static int second;
static std::tuple<pthread_t&, int&> tied(task.thread, first);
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
    std::tuple<pthread_t&, int&> other(spare, second);
    std::swap(tied, other);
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
