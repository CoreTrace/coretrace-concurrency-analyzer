// SPDX-License-Identifier: Apache-2.0
// Other units may name the task. The writer has the library call count, which another unit defines,
// on each value of an array. That code may replace the handle of the task, which its unit may name
// as it names any other: main's join may not wait for the writer (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <algorithm>
#include <array>
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

Task task;
void count(int& value);
static int shared;

static void* writer(void* argument)
{
    static_cast<void>(argument);
    std::array<int, 2> values{1, 2};
    std::for_each(values.begin(), values.end(), count);
    shared += 1;
    return nullptr;
}

int main()
{
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
