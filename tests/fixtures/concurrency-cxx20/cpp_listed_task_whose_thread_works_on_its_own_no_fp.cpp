// SPDX-License-Identifier: Apache-2.0
// main lists a task it makes in a vector. The writer prints and changes the texts and the values of
// that task: the list may give back the address of the task, but what works on texts and numbers
// does not. main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <algorithm>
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

static std::vector<Task*> tasks;
static int shared;

static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    std::cout << mine->text << mine->count << "\n";
    mine->text += "b";
    mine->values.push_back(1);
    std::sort(mine->values.begin(), mine->values.end());
    shared += 1;
    return nullptr;
}

int main()
{
    Task* task = new Task;
    tasks.push_back(task);
    pthread_create(&task->thread, nullptr, writer, task);
    pthread_join(task->thread, nullptr);
    return shared;
}
