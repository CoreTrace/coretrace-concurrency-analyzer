// SPDX-License-Identifier: Apache-2.0
// main puts the address of the task in an array, and has the library copy to a list what a view of
// that array leads to. Through that list, the writer puts the identifier of idle in its own handle,
// under the lock main reads it with: main's join may wait for idle while the writer still runs
// (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <algorithm>
#include <pthread.h>
#include <span>
#include <vector>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

static Task task;
static Task* array[1];
static std::span<Task*> view(array);
static std::vector<Task*> tasks(1);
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
    tasks.front()->thread = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return argument;
}

int main()
{
    array[0] = &task;
    std::ranges::copy(view, tasks.begin());
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
