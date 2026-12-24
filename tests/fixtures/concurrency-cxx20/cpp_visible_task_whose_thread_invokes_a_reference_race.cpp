// SPDX-License-Identifier: Apache-2.0
// Other units may name the task. The writer has the library call a function one of them chooses, by
// a reference to it: that function may replace the handle of the writer, and main's join then not
// wait for it (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <functional>
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

Task task;
static pthread_t spare;
static int shared;

extern void (*hook)();

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    std::invoke(*hook);
    shared += 1;
    return argument;
}

int main()
{
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
