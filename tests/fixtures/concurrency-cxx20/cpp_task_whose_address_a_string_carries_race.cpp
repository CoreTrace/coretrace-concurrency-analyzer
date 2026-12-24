// SPDX-License-Identifier: Apache-2.0
// main copies the bytes of the task's address into a string other units read. The writer calls
// report, which another unit defines: report may put another identifier in the handle, main's join
// may then wait for another thread, and the writer still run (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <string>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

void report();
std::string message;
static int shared;

static void* writer(void* argument)
{
    static_cast<void>(argument);
    report();
    shared += 1;
    return nullptr;
}

int main()
{
    static Task task;
    Task* kept = &task;
    message.assign(reinterpret_cast<const char*>(&kept), sizeof kept);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
