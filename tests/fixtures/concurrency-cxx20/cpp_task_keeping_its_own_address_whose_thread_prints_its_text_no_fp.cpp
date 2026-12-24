// SPDX-License-Identifier: Apache-2.0
// The task keeps its own address beside a std::string. The writer prints the string, whose
// functions give back a place in the task, and calls report, which another unit defines: printf
// reads that text only, not the address beside it, and report cannot reach the handle. main's join
// ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <cstdio>
#include <pthread.h>
#include <string>

struct Task
{
    Task* self = nullptr;
    std::string text;
    pthread_t thread{};
};

void report();
static Task task;
static int shared;

static void* writer(void* argument)
{
    static_cast<void>(argument);
    report();
    std::printf("%s\n", task.text.c_str());
    shared += 1;
    return nullptr;
}

int main()
{
    task.self = &task;
    task.text = "writer";
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return task.self == &task ? shared : 1;
}
