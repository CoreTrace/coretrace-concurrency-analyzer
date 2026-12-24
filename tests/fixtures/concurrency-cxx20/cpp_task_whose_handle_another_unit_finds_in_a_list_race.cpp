// SPDX-License-Identifier: Apache-2.0
// main lists the task, and has the library copy that list to one other units name, through an
// iterator: no call hands the library that second list with the address. The writer calls a
// function of another unit, which may find the task there and replace its handle: main's join may
// not wait for the writer (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment. No missing join:
// the unit starts one thread, and joins it.
#include <algorithm>
#include <pthread.h>
#include <vector>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

void elsewhere();
std::vector<Task*> seen(1);
static std::vector<Task*> tasks;
static Task task;
static int shared;

static void* writer(void* argument)
{
    elsewhere();
    shared += 1;
    return argument;
}

int main()
{
    tasks.push_back(&task);
    std::copy(tasks.begin(), tasks.end(), seen.begin());
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
