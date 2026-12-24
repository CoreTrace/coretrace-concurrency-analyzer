// SPDX-License-Identifier: Apache-2.0
// main has an iterator put the address of the task in a list, through which the writer counts: the
// iterator comes from that list, and from nothing other units read. main's join ends the writer
// before main reads shared (#241, #267).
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
static std::vector<Task*> tasks(1);
static int shared;

static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    mine->count = 0;
    tasks.front()->count += 1;
    shared += 1;
    return nullptr;
}

int main()
{
    Task* task = &only;
    const std::vector<Task*>::iterator first = tasks.begin();
    *first = task;
    pthread_create(&task->thread, nullptr, writer, task);
    pthread_join(task->thread, nullptr);
    return shared;
}
