// SPDX-License-Identifier: Apache-2.0
// main lists the task. The writer runs a lambda that captures that list by reference, and counts
// through it: the pointer the lambda holds leads to the list, which leads to the start of the task.
// main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <array>
#include <pthread.h>
#include <string>
#include <vector>

struct Task
{
    int count = 0;
    std::array<int, 4> counts{};
    std::string text = "a";
    std::vector<int> values;
    pthread_t thread{};
};

static Task only;
static std::vector<Task*> tasks;
static int shared;

static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    mine->count = 0;
    const auto change = [&list = tasks] { list.front()->count += 1; };
    change();
    shared += 1;
    return nullptr;
}

int main()
{
    Task* task = &only;
    tasks.push_back(task);
    pthread_create(&task->thread, nullptr, writer, task);
    pthread_join(task->thread, nullptr);
    return shared;
}
