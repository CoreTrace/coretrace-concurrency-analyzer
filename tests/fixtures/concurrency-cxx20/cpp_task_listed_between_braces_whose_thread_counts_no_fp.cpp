// SPDX-License-Identifier: Apache-2.0
// main lists the task between braces, in a vector. The writer prints, then goes through that list
// and changes the count of the task there: the braces lead the library to the address of the task,
// and to nothing else. main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <array>
#include <iostream>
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
static std::vector<Task*> tasks{&only};
static int shared;

static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    std::cout << mine->text << "\n";
    for (Task* one : tasks)
        one->count += 1;
    shared += 1;
    return nullptr;
}

int main()
{
    Task* task = &only;
    pthread_create(&task->thread, nullptr, writer, task);
    pthread_join(task->thread, nullptr);
    return shared;
}
