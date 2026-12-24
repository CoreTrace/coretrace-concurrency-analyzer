// SPDX-License-Identifier: Apache-2.0
// main keeps the address of the task as an exception, in a variable the library destroys once the
// program exits. The writer throws it, and counts through what it catches: main's join ends the
// writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <exception>
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

static Task task;
static std::exception_ptr kept;
static int shared;

static void* writer(void* argument)
{
    try
    {
        std::rethrow_exception(kept);
    }
    catch (Task* one)
    {
        one->count += 1;
    }
    shared += 1;
    return argument;
}

int main()
{
    kept = std::make_exception_ptr(&task);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
