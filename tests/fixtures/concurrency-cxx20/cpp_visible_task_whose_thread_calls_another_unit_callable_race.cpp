// SPDX-License-Identifier: Apache-2.0
// Other units may name the task. The writer calls through a std::function another unit fills. That
// code may replace the handle of the task, which its unit may name as it names any other: main's
// join may not wait for the writer (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <functional>
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

Task task;
extern std::function<void()> hook;
static int shared;

static void* writer(void* argument)
{
    static_cast<void>(argument);
    hook();
    shared += 1;
    return nullptr;
}

int main()
{
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
