// SPDX-License-Identifier: Apache-2.0
// The writer ties two counts of its task, and has the library give them numbers at once: none of
// these references leads to its handle. main's join ends the writer before main reads shared (#241,
// #267).
// Expected: no data race and no missing join.
#include <array>
#include <pthread.h>
#include <string>
#include <tuple>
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
static int shared;

static void* writer(void* argument)
{
    Task* mine = static_cast<Task*>(argument);
    std::tie(mine->count, mine->counts[1]) = std::make_tuple(1, 2);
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
