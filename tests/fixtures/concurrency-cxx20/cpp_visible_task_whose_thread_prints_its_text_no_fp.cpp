// SPDX-License-Identifier: Apache-2.0
// Other units see the task, and a static pointer keeps its address. The writer prints its text, a
// std::string whose functions this unit may hold and which leads into the task itself: printf only
// reads it. main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <cstdio>
#include <pthread.h>
#include <string>

struct Task
{
    int count = 0;
    std::string text;
    pthread_t thread{};
};

Task task;
static Task* current;
static int shared;

static void* writer(void* argument)
{
    static_cast<void>(argument);
    std::printf("%s\n", task.text.c_str());
    shared += 1;
    return nullptr;
}

int main()
{
    task.text = std::to_string(shared);
    current = &task;
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return current != nullptr ? shared : 1;
}
