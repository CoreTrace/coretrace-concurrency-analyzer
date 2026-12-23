// SPDX-License-Identifier: Apache-2.0
// A static pointer keeps the address of the task, which holds a std::mutex, a
// std::condition_variable and a std::vector. Its constructor and its destructor, which the runtime
// calls at exit, the guards and the wait all take places in it, and keep none. The writer calls
// report, which another unit defines and which cannot reach the handle: main's join ends the writer
// before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <condition_variable>
#include <mutex>
#include <pthread.h>
#include <vector>

struct Task
{
    int count = 0;
    bool ready = false;
    std::mutex lock;
    std::condition_variable changed;
    std::vector<int> counts;
    pthread_t thread{};
};

void report();
static Task task;
static Task* current;
static int shared;

static void* writer(void* argument)
{
    static_cast<void>(argument);
    report();
    {
        std::lock_guard<std::mutex> held(task.lock);
        task.ready = true;
        task.changed.notify_one();
    }
    shared += 1;
    return nullptr;
}

int main()
{
    current = &task;
    task.counts.push_back(1);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    {
        std::unique_lock<std::mutex> held(current->lock);
        while (!current->ready)
            current->changed.wait(held);
    }
    pthread_join(task.thread, nullptr);
    return shared;
}
