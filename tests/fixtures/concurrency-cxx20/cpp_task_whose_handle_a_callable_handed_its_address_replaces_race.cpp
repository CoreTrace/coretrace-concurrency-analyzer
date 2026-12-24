// SPDX-License-Identifier: Apache-2.0
// main keeps the address of the task in a vector. The writer has the library hand each address
// there to a lambda, which puts the identifier of idle in the handle it leads to, under the lock
// main reads it with: the code the library runs reaches what the vector holds. main's join may wait
// for idle while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <algorithm>
#include <pthread.h>
#include <string>
#include <vector>

struct Task
{
    int count = 0;
    std::string text = "a";
    pthread_t thread{};
};

static Task task;
static pthread_t spare;
static pthread_mutex_t guard = PTHREAD_MUTEX_INITIALIZER;
static std::vector<Task*> tasks;
static int shared;

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    static_cast<void>(argument);
    pthread_mutex_lock(&guard);
    std::for_each(tasks.begin(), tasks.end(), [](Task* one) { one->thread = spare; });
    pthread_mutex_unlock(&guard);
    shared += 1;
    return nullptr;
}

int main()
{
    tasks.push_back(&task);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
