// SPDX-License-Identifier: Apache-2.0
// main puts the address of the task in the first free slot of a vector, and the writer counts in
// the task it takes from there. The destructor of the vector, which runs once the program exits,
// puts nothing in it: main's join ends the writer before main reads shared (#241, #267).
// Expected: no data race and no missing join.
#include <pthread.h>
#include <vector>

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
static std::vector<Slot> slots(4);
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
