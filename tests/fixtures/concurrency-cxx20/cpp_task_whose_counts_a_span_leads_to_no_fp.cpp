// SPDX-License-Identifier: Apache-2.0
// main keeps a view of the counts of the task. Through it, the writer has the library fill them,
// then changes one: a view keeps to the array it leads to. main's join ends the writer before main
// reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <algorithm>
#include <array>
#include <pthread.h>
#include <span>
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
static std::span<int> counts;
static int shared;

static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    mine->count = 0;
    std::fill(counts.begin(), counts.end(), 1);
    std::ranges::fill(counts, 2);
    counts.front() += 1;
    shared += 1;
    return nullptr;
}

int main()
{
    Task* task = &only;
    counts = task->counts;
    pthread_create(&task->thread, nullptr, writer, task);
    pthread_join(task->thread, nullptr);
    return shared;
}
