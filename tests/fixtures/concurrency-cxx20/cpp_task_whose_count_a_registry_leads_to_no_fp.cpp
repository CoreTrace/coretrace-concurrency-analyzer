// SPDX-License-Identifier: Apache-2.0
// main lists the task in a registry that a function gives, and the writer counts through it. The
// destructor of the registry, which the first call registers, runs once the program exits. main's
// join ends the writer before main reads shared (#241, #267).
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

struct Registry
{
    std::vector<Task*> tasks;
};

static Task only;

static Registry& registry()
{
    static Registry kept;
    return kept;
}

static int shared;

static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    mine->count = 0;
    registry().tasks.front()->count += 1;
    shared += 1;
    return nullptr;
}

int main()
{
    Task* task = &only;
    registry().tasks.push_back(task);
    pthread_create(&task->thread, nullptr, writer, task);
    pthread_join(task->thread, nullptr);
    return shared;
}
