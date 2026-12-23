// SPDX-License-Identifier: Apache-2.0
// The writer is handed the task and, under a std::lock_guard, puts the identifier of idle in its
// own handle: main's join, which reads the handle, may wait for idle while the writer still runs
// (#210, #241, #267).
// Expected: two data races, main's join reading the handle against the writer's write of it, and
// main's read of shared against the writer's increment. One missing join: main joins one of the two
// threads.
#include <mutex>
#include <pthread.h>

struct Task
{
    int count = 0;
    std::mutex lock;
    pthread_t thread{};
    pthread_t spare{};
};

static int shared;

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    {
        std::lock_guard<std::mutex> held(mine->lock);
        mine->thread = mine->spare;
    }
    shared += 1;
    return nullptr;
}

int main()
{
    Task task;
    pthread_create(&task.spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_join(task.thread, nullptr);
    return shared;
}
