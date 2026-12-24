// SPDX-License-Identifier: Apache-2.0
// Other units may name the task. The writer has the library bind a function of the program to its
// operands, and counts what calling it gives: what the library makes to hold them is no function
// another unit chooses. main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <functional>
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

Task task;
static int shared;

static int sum(int one, int two, int three, int four)
{
    return one + two + three + four;
}

static void* writer(void* argument)
{
    task.count = std::bind(sum, 1, 2, 3, 4)();
    shared += 1;
    return argument;
}

int main()
{
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
