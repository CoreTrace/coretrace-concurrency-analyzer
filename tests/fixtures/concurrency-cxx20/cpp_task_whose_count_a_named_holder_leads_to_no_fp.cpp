// SPDX-License-Identifier: Apache-2.0
// An object that has a name holds the address of the task, and a static pointer that of the object.
// Through that pointer, main has the library change the name, which leads to no more, and the
// writer counts: main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <string>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

struct Holder
{
    std::string name;
    Task* held = nullptr;
};

static Task task;
static Holder holder;
static Holder* where = &holder;
static int shared;

static void* writer(void* argument)
{
    where->held->count += 1;
    shared += 1;
    return argument;
}

int main()
{
    where->name = "a";
    where->held = &task;
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
