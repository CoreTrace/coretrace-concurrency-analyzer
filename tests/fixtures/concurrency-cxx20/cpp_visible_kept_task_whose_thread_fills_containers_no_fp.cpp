// SPDX-License-Identifier: Apache-2.0
// Other units may name the task, and this one keeps its address in a pointer of its own. The writer
// prints a text of the task, writes through the reference a map gives back, and in an object it has
// the library make: none of these pointers is the address of the task, which no unit gives to the
// library. main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <iostream>
#include <map>
#include <memory>
#include <pthread.h>
#include <string>

struct Task
{
    int count = 0;
    std::string text = "a";
    std::map<std::string, int> seen;
    pthread_t thread{};
};

Task task;
static Task* current = &task;
static int shared;

static void* writer(void* argument)
{
    static_cast<void>(argument);
    std::cout << task.text << current->count << "\n";
    task.seen["a"] = 1;
    const std::unique_ptr<int> box = std::make_unique<int>(3);
    *box += 1;
    shared += *box;
    return nullptr;
}

int main()
{
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
