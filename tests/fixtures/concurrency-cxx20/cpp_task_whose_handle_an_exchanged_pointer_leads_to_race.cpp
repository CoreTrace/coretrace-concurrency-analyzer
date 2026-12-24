// SPDX-License-Identifier: Apache-2.0
// main lists the address of the task in a record of the program, whose pointer tells no type, and
// has the library exchange that pointer with another. Through the latter, the writer puts the
// identifier of idle in its own handle, under the lock main reads it with. main's join may wait for
// idle while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <pthread.h>
#include <string>
#include <utility>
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
struct Box
{
    void* data;
};

static std::vector<Box> boxes;
static void* held;
static int shared;

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    static_cast<void>(argument);
    pthread_mutex_lock(&guard);
    static_cast<Task*>(held)->thread = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return nullptr;
}

int main()
{
    boxes.push_back({&task});
    std::swap(boxes.front().data, held);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
