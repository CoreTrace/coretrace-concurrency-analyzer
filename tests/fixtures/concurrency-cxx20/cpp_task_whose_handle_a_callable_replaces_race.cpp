// SPDX-License-Identifier: Apache-2.0
// Through a std::function, the writer calls a lambda that puts the identifier of idle in the
// writer's handle, under the lock main reads it with: the library runs that code of the program.
// main's join may wait for idle while the writer still runs (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins one of the two threads.
#include <functional>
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
static int shared;

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    const std::function<void()> change = [mine] { mine->thread = spare; };
    pthread_mutex_lock(&guard);
    change();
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
