// SPDX-License-Identifier: Apache-2.0
// start fills the handle of the task it is handed with a writer that prints a text of that task.
// The stream the first print gives back is no place of the task, which the call of start names:
// stop's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <iostream>
#include <pthread.h>
#include <string>

struct Task
{
    int count = 0;
    std::string text = "a";
    pthread_t thread{};
};

static Task task;
static int shared;

static void* writer(void* argument)
{
    std::cout << static_cast<Task*>(argument)->text << "\n";
    shared += 1;
    return nullptr;
}

static void start(Task* one)
{
    pthread_create(&one->thread, nullptr, writer, one);
}

static void stop(Task* one)
{
    pthread_join(one->thread, nullptr);
}

int main()
{
    start(&task);
    stop(&task);
    return shared;
}
