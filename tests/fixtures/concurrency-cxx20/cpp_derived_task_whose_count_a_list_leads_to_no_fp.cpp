// SPDX-License-Identifier: Apache-2.0
// The class of the task derives from another, which holds the handle: before the program starts,
// the type clang gives the task has the name of neither. The writer counts in a field of its own,
// through a list that holds the address of the task: main's join ends the writer before main reads
// shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <vector>

struct Started
{
    int count = 0;
    pthread_t thread{};
};

struct Task : Started
{
    int rounds = 0;
};

static Task task;
static std::vector<Task*> tasks(1, &task);
static int shared;

static void* writer(void* argument)
{
    tasks.front()->rounds += 1;
    shared += 1;
    return argument;
}

int main()
{
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
