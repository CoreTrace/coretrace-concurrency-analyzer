// SPDX-License-Identifier: Apache-2.0
// A list holds the address of the task, and a static pointer leads to where it does. The writer
// calls a function of another unit, which reaches none of them, and counts through that pointer:
// main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <vector>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

static Task task;
static std::vector<Task*> tasks(1);
static Task** seen;
static int shared;

void other();

static void* writer(void* argument)
{
    other();
    (*seen)->count += 1;
    shared += 1;
    return argument;
}

int main()
{
    seen = &tasks[0];
    tasks[0] = &task;
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
