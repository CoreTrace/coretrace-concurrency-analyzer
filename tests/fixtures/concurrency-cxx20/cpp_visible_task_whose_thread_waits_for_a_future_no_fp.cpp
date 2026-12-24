// SPDX-License-Identifier: Apache-2.0
// Other units may name the task. The writer waits for what the library runs on a thread of its own,
// and joins that thread through a pointer to do so: neither runs code of another unit. main's join
// ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <future>
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

Task task;
static std::future<int> result;
static int shared;

static int one()
{
    return 1;
}

static void* writer(void* argument)
{
    task.count = result.get();
    shared += 1;
    return argument;
}

int main()
{
    result = std::async(std::launch::async, one);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
