// SPDX-License-Identifier: Apache-2.0
// main puts the address of the task in a slot that has a name, and the writer counts in the task it
// finds by that name. The library destroys the slots by a function of the program, to which it
// hands slots and no task: main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <array>
#include <pthread.h>
#include <string>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

struct Slot
{
    int number = 0;
    std::string name;
    Task* task = nullptr;
};

static Task task;
static std::array<Slot, 4> slots;
static int shared;

static Task* find(const char* name)
{
    for (const Slot& slot : slots)
        if (slot.number > 0 && slot.name == name)
            return slot.task;
    return &task;
}

static void* writer(void* argument)
{
    find("a")->count += 1;
    shared += 1;
    return argument;
}

int main()
{
    slots[2].number = 1;
    slots[2].name = "a";
    slots[2].task = &task;
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
