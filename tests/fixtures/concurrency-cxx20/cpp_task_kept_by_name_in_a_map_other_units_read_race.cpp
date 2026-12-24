// SPDX-License-Identifier: Apache-2.0
// main puts the address of the task, under a name, in a map other units read. The functions of the
// map take a std::string beside the address, and keep it. The writer calls report, which another
// unit defines: report may put another identifier in the handle, main's join may then wait for
// another thread, and the writer still run (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <map>
#include <pthread.h>
#include <string>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

void report();
std::map<std::string, Task*> tasks;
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
    tasks.emplace("writer", &task);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
