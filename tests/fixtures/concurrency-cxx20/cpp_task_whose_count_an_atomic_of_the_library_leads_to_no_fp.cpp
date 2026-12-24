// SPDX-License-Identifier: Apache-2.0
// main puts the address of the task in the first free atomic pointer of an array, and the writer
// counts in the task it takes from there. That the exchange succeeds is no address: main's join
// ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <array>
#include <atomic>
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

static Task task;
static std::array<std::atomic<Task*>, 4> current;
static int shared;

static void put(Task* one)
{
    for (std::atomic<Task*>& each : current)
    {
        Task* none = nullptr;
        if (each.compare_exchange_strong(none, one))
            return;
    }
}

static Task* take()
{
    for (std::atomic<Task*>& each : current)
        if (Task* one = each.exchange(nullptr))
            return one;
    return &task;
}

static void* writer(void* argument)
{
    take()->count += 1;
    shared += 1;
    return argument;
}

int main()
{
    put(&task);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
