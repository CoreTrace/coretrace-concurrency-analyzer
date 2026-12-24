// SPDX-License-Identifier: Apache-2.0
// main has the library make a class of the program from its pointer to the task: that class keeps a
// reference to the pointer, through which main has it lead to another task, whose handle is its
// own. main's join then fails, and the writer may still run (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. One missing join:
// main joins itself in place of the writer.
#include <pthread.h>
#include <utility>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

struct Keeping
{
    Task** at;

    explicit Keeping(Task*& from) : at(&from) {}
};

static Task task;
static Task other;
static int shared;

static void* writer(void* argument)
{
    shared += 1;
    return argument;
}

int main()
{
    Task* one = &task;
    std::pair<int, Keeping> kept(1, one);
    other.thread = pthread_self();
    pthread_create(&task.thread, nullptr, writer, nullptr);
    *kept.second.at = &other;
    pthread_join(one->thread, nullptr);
    return shared;
}
