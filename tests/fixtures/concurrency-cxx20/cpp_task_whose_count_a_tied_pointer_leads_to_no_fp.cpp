// SPDX-License-Identifier: Apache-2.0
// main keeps the address of the task in a pair. The writer ties a pointer and a number, has the
// library give them what that pair holds, and counts through the pointer. main's join ends the
// writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <array>
#include <pthread.h>
#include <string>
#include <tuple>
#include <utility>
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
static std::pair<Task*, int> held;
static int shared;

static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    mine->count = 0;
    Task* one = nullptr;
    int number = 0;
    std::tie(one, number) = held;
    one->count += number;
    shared += 1;
    return nullptr;
}

int main()
{
    Task* task = &only;
    held = {task, 1};
    pthread_create(&task->thread, nullptr, writer, task);
    pthread_join(task->thread, nullptr);
    return shared;
}
