// SPDX-License-Identifier: Apache-2.0
// main has a pointer of the library own the task, which notes it there. Through that note, the
// writer finds the task and puts the identifier of idle in its own handle, under the lock main
// reads it with: main's join may wait for idle while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <memory>
#include <pthread.h>
#include <string>

struct Task : std::enable_shared_from_this<Task>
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
    static_cast<void>(argument);
    pthread_mutex_lock(&guard);
    task.shared_from_this()->thread = spare;
    pthread_mutex_unlock(&guard);
    shared += 1;
    return nullptr;
}

int main()
{
    const std::shared_ptr<Task> owner(&task, [](Task*) {});
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_mutex_lock(&guard);
    const pthread_t started = task.thread;
    pthread_mutex_unlock(&guard);
    pthread_join(started, nullptr);
    return shared;
}
