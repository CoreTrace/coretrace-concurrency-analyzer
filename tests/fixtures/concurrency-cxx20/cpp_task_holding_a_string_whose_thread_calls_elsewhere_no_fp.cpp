// SPDX-License-Identifier: Apache-2.0
// A static pointer keeps the address of the task, which holds a std::string. The members of the
// string take places in the task and give some back, and keep none. The writer calls report, which
// another unit defines and which cannot reach the handle: main's join ends the writer before main
// reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <string>

struct Task
{
    int count = 0;
    std::string name;
    pthread_t thread{};
};

void report();
static Task* current;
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
    Task task;
    current = &task;
    task.name = "writer";
    task.name += "s";
    if (current == nullptr || task.name.empty())
        return 1;
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
