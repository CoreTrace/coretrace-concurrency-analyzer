// SPDX-License-Identifier: Apache-2.0
// main lists the task, whose class has a virtual destructor and ends with bytes that only pad it.
// The writer counts through the reference the library gives: main's join ends the writer before
// main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <functional>
#include <pthread.h>
#include <vector>

struct Named
{
    virtual ~Named() = default;
    int kind = 0;
};

struct Task : Named
{
    pthread_t thread{};
    int count = 0;
};

static Task task;
static std::vector<std::reference_wrapper<Task>> tasks;
static int shared;

static void* writer(void* argument)
{
    tasks.front().get().count += 1;
    shared += 1;
    return argument;
}

int main()
{
    tasks.push_back(task);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
