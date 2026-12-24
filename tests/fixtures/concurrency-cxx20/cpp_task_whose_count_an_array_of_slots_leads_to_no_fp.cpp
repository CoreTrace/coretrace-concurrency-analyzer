// SPDX-License-Identifier: Apache-2.0
// main puts the address of the task in the first free slot of an array, along which a pointer
// moves, and the writer counts in the task it takes from there. A slot has the size of a task, and
// is none: main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <array>
#include <pthread.h>

struct Task
{
    int count = 0;
    pthread_t thread{};
};

struct Slot
{
    bool used = false;
    Task* task = nullptr;
};

static Task task;
static std::array<Slot, 4> slots;
static int shared;

static void put(Task* one)
{
    for (Slot& slot : slots)
        if (!slot.used)
        {
            slot.used = true;
            slot.task = one;
            return;
        }
}

static Task* take()
{
    for (Slot& slot : slots)
        if (slot.used)
        {
            slot.used = false;
            return slot.task;
        }
    return &task;
}

static void* writer(void* argument)
{
    take()->count += 1;
    shared += 1;
    return argument;
}

int main()
{
    put(&task);
    pthread_create(&task.thread, nullptr, writer, nullptr);
    pthread_join(task.thread, nullptr);
    return shared;
}
