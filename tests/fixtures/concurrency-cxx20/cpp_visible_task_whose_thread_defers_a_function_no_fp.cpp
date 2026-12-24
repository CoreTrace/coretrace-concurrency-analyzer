// SPDX-License-Identifier: Apache-2.0
// Other units may name the task. The writer has the library defer a function of the program, which
// counts: what it makes to hold the result is no function another unit chooses. main's join ends
// the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <future>
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

Task task;
static int shared;

static int one()
{
    return 1;
}

static void* writer(void* argument)
{
    task.count = std::async(std::launch::deferred, one).get();
    shared += 1;
    return argument;
}

int main()
{
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
