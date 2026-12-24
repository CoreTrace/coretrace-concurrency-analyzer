// SPDX-License-Identifier: Apache-2.0
// main keeps the address of the task in an optional, then in a map it fills from there, through
// which the writer counts: main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <optional>
#include <pthread.h>
#include <unordered_map>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

static Task task;
static std::optional<Task*> kept;
static std::unordered_map<int, Task*> by_number;
static int shared;

static void* writer(void* argument)
{
    by_number.at(1)->count += 1;
    shared += 1;
    return argument;
}

int main()
{
    kept = &task;
    by_number.insert({1, *kept});
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
