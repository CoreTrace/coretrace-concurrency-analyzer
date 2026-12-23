// SPDX-License-Identifier: Apache-2.0
// show, an inline function, puts the address of the task in a pointer other units read. The writer
// calls report, which another unit defines: report may put another identifier in the handle, main's
// join may then wait for another thread, and the writer still run (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

void report();
Task* shown = nullptr;
static int shared;

inline void show(Task** place, Task& task)
{
    *place = &task;
}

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
    show(&shown, task);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
