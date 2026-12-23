// SPDX-License-Identifier: Apache-2.0
// The writer is handed the task and takes its lock with a std::lock_guard to change another field:
// the guard writes nothing of the task but the lock, and main's join ends the writer before main
// reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <mutex>
#include <pthread.h>

struct Task
{
    int count = 0;
    std::mutex lock;
    pthread_t thread{};
    pthread_t spare{};
};

static Task task;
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
        mine->count += 1;
    }
    shared += 1;
    return nullptr;
}

int main()
{
    pthread_create(&task.spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, &task);
    pthread_join(task.thread, nullptr);
    int seen = shared + task.count;
    pthread_join(task.spare, nullptr);
    return seen;
}
