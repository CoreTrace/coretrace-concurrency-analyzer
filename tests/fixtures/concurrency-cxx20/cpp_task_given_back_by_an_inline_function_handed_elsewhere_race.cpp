// SPDX-License-Identifier: Apache-2.0
// main hands watch, which another unit defines, what counted gives back: the task itself. The
// writer calls report, which that unit defines too: report may put another identifier in the
// handle, main's join may then wait for another thread, and the writer still run (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

void watch(Task& task);
void report();
static int shared;

inline Task& counted(Task& task)
{
    task.count += 1;
    return task;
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
    watch(counted(task));
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
