// SPDX-License-Identifier: Apache-2.0
// main lists a task it makes in a vector. The writer goes through that list, by itself and through
// the library, and changes the counts and the text of each task there: the list gives back the
// address it was handed, at the start of the task, and none of these is its handle. main's join
// ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <algorithm>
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

static std::vector<Task*> tasks;
static int shared;

static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    mine->count = 0;
    for (Task* one : tasks)
        one->text = "b";
    std::for_each(tasks.begin(), tasks.end(), [](Task* one) { one->count += 1; });
    std::sort(tasks.begin(), tasks.end(), [](const Task* one, const Task* other) { return one->count < other->count; });
    tasks.front()->count += 1;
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
