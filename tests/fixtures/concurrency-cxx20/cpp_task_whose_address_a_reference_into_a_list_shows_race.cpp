// SPDX-License-Identifier: Apache-2.0
// A list holds the address of the task, and a pointer other units may name leads to where it does.
// The writer calls a function of another unit, which may take the task from there and replace its
// handle: main's join may then not wait for the writer (#241, #267).
// Expected: one data race, main's read of shared against the writer's increment, and no missing
// join.
#include <pthread.h>
#include <vector>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

static Task task;
static std::vector<Task*> tasks(1);
static pthread_t spare;
static int shared;

extern Task** seen;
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
    seen = &tasks[0];
    tasks[0] = &task;
    pthread_create(&spare, nullptr, idle, nullptr);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    pthread_join(spare, nullptr);
    return shared;
}
