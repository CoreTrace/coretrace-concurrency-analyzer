// SPDX-License-Identifier: Apache-2.0
// main has the library put the address of the task in a pointer of another unit, among others tied
// together. The writer calls a function of that unit, which may replace its handle through that
// pointer: main's join may then not wait for the writer (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <tuple>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

static Task task;
static int number;
static pthread_t spare;
static int shared;

Task*& place();
void change();

static void* idle(void* argument)
{
    return argument;
}

static void* writer(void* argument)
{
    change();
    shared += 1;
    return argument;
}

int main()
{
    std::tie(place(), number) = std::make_tuple(&task, 1);
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
