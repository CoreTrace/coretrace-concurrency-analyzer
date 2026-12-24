// SPDX-License-Identifier: Apache-2.0
// main keeps the address of the task in an object it makes, and lists that object. The writer goes
// from the list to that object, from it to the task, and counts. main's join ends the writer before
// main reads shared (#241, #267).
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

struct Holder
{
    int number = 0;
    Task* held = nullptr;
};

static Task only;
static std::vector<Holder*> holders;
static int shared;

static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    mine->count = 0;
    holders.front()->held->count += 1;
    shared += 1;
    return nullptr;
}

int main()
{
    Task* task = &only;
    Holder* holder = new Holder;
    holder->held = task;
    holders.push_back(holder);
    pthread_create(&task->thread, nullptr, writer, task);
    pthread_join(task->thread, nullptr);
    return shared;
}
