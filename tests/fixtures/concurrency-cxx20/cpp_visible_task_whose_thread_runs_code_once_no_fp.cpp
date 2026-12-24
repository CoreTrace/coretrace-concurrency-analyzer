// SPDX-License-Identifier: Apache-2.0
// Other units may name the task. The writer has the library call a function of this one, once, and
// keeps a promise: the library runs both through pointers and objects of its own, which no other
// unit fills. main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <future>
#include <mutex>
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

Task task;
static std::once_flag once;
static std::promise<int> promised;
static int shared;

static void count()
{
    task.count += 1;
}

static void* writer(void* argument)
{
    std::call_once(once, count);
    promised.set_value(1);
    shared += 1;
    return argument;
}

int main()
{
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
