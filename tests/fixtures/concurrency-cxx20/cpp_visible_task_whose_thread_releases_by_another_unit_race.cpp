// SPDX-License-Identifier: Apache-2.0
// Other units may name the task. main has a pointer of the library own a number, and release it by
// the function drop, which another unit defines. The writer has the library release it. That code
// may replace the handle of the task, which its unit may name as it names any other: main's join
// may not wait for the writer (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <memory>
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

Task task;
void drop(int* number);
static int number;
static std::unique_ptr<int, void (*)(int*)> owned(nullptr, nullptr);
static int shared;

static void* writer(void* argument)
{
    static_cast<void>(argument);
    owned.reset();
    shared += 1;
    return nullptr;
}

int main()
{
    owned = std::unique_ptr<int, void (*)(int*)>(&number, drop);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
